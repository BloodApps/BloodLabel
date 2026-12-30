// The shaders of the package `scene`: one lit material shader for every surface, a background,
// a small bloom chain for the glow and the step that turns the light into a picture.
// Kept cheap on purpose, see docs/scene.md.

struct Occluder {
    // xyz: centre, w: 0 none, 1 disk, 2 rectangle
    center: vec4f,
    // xyz: first axis in its plane, w: radius or half width
    u: vec4f,
    // xyz: second axis in its plane, w: half height
    v: vec4f,
}

// A line on the floor under something that touches it.
struct Contact {
    a: vec4f, // xyz: one end, w: how far the darkening reaches
    b: vec4f, // xyz: other end, w: strength 0..1
}

struct Frame {
    view_proj: mat4x4f,
    eye: vec4f,
    key_dir: vec4f,   // towards the light
    key_color: vec4f,
    rim_dir: vec4f,
    rim_color: vec4f,
    bg_low: vec4f,
    bg_high: vec4f,
    viewport: vec4f,  // width, height, 1/width, 1/height
    post: vec4f,      // exposure, bloom, vignette, floor reflectivity
    occluders: array<Occluder, 4>,
    contacts: array<Contact, 4>,
}

struct Draw {
    model: mat4x4f,
    color: vec4f, // linear rgb, alpha
    surf: vec4f,  // roughness, f0, anisotropy, kind
    extra: vec4f, // glow, occluders to leave out (bits), mirrored in the floor, floor height
}

@group(0) @binding(0) var<uniform> frame: Frame;
@group(0) @binding(1) var<storage, read> draws: array<Draw>;
@group(1) @binding(0) var tex: texture_2d<f32>;
@group(1) @binding(1) var tex_samp: sampler;

const KIND_PLAIN = 0;
const KIND_VINYL = 1;
const KIND_FLOOR = 2;
const KIND_GLOW = 3;
const PI = 3.14159265;

struct VOut {
    @builtin(position) pos: vec4f,
    @location(0) world: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(3) tangent: vec3f,
    @location(4) @interpolate(flat) draw: u32,
}

@vertex
fn mesh_vs(
    @location(0) pos: vec3f,
    @location(1) normal: vec3f,
    @location(2) uv: vec2f,
    @location(3) tangent: vec3f,
    @builtin(instance_index) ix: u32,
) -> VOut {
    let d = draws[ix];
    let world = d.model * vec4f(pos, 1.0);
    var shown = world.xyz;
    // A mirrored draw is rasterized below the floor, but lit where the real surface is.
    if (d.extra.z > 0.5) { shown.y = 2.0 * d.extra.w - shown.y; }
    var out: VOut;
    out.pos = frame.view_proj * vec4f(shown, 1.0);
    out.world = world.xyz;
    out.normal = (d.model * vec4f(normal, 0.0)).xyz;
    out.tangent = (d.model * vec4f(tangent, 0.0)).xyz;
    out.uv = uv;
    out.draw = ix;
    return out;
}

// The studio behind everything, from screen coordinates 0..1.
fn backdrop(uv: vec2f) -> vec3f {
    var c = mix(frame.bg_high.rgb, frame.bg_low.rgb, smoothstep(0.0, 1.0, uv.y));
    let d = (uv - vec2f(0.5, 0.42)) * vec2f(frame.viewport.x * frame.viewport.w, 1.0);
    c += frame.bg_high.rgb * 1.4 * exp(-dot(d, d) * 5.0);
    return c;
}

// One soft light panel as seen in direction `d`. Rougher surfaces see it wider and dimmer.
fn panel(d: vec3f, n: vec3f, half: vec2f, soft: f32) -> f32 {
    let z = dot(d, n);
    if (z <= 0.05) { return 0.0; }
    let r = normalize(cross(vec3f(0.0, 1.0, 0.0), n));
    let u = cross(n, r);
    let p = vec2f(dot(d, r), dot(d, u)) / z;
    let q = abs(p) - half;
    let dist = length(max(q, vec2f(0.0))) + min(max(q.x, q.y), 0.0);
    return (1.0 - smoothstep(-soft, soft, dist)) * min(1.0, (half.x + 0.05) / (half.x + soft));
}

fn environment(d: vec3f, rough: f32) -> vec3f {
    let soft = 0.03 + rough * rough * 1.6;
    var c = mix(vec3f(0.012, 0.012, 0.018), vec3f(0.07, 0.08, 0.12), smoothstep(-0.25, 0.9, d.y));
    c += vec3f(2.6, 2.45, 2.25) * panel(d, vec3f(-0.485, 0.728, 0.485), vec2f(0.55, 0.22), soft);
    c += vec3f(0.35, 0.55, 0.95) * panel(d, vec3f(0.928, 0.186, 0.323), vec2f(0.1, 0.7), soft);
    c += vec3f(1.1, 0.34, 0.5) * panel(d, vec3f(-0.6, 0.265, -0.755), vec2f(0.75, 0.1), soft);
    c += vec3f(0.5, 0.45, 0.42) * panel(d, vec3f(0.152, 0.305, 0.94), vec2f(0.9, 0.035), soft);
    return c;
}

// How much of the key light reaches `p`: 0 behind an occluder, 1 free, soft in between.
fn key_shadow(p: vec3f, skip: u32) -> f32 {
    let l = frame.key_dir.xyz;
    var lit = 1.0;
    for (var i = 0u; i < 4u; i++) {
        let o = frame.occluders[i];
        if (o.center.w < 0.5 || (skip & (1u << i)) != 0u) { continue; }
        let n = cross(o.u.xyz, o.v.xyz);
        let facing = dot(l, n);
        if (abs(facing) < 0.02) { continue; }
        let t = dot(o.center.xyz - p, n) / facing;
        if (t <= 0.005) { continue; }
        let h = p + l * t - o.center.xyz;
        let q = vec2f(dot(h, o.u.xyz), dot(h, o.v.xyz));
        var dist: f32;
        if (o.center.w < 1.5) {
            dist = length(q) - o.u.w;
        } else {
            let b = abs(q) - vec2f(o.u.w, o.v.w);
            dist = length(max(b, vec2f(0.0))) + min(max(b.x, b.y), 0.0);
        }
        // The farther the occluder, the softer the edge.
        let soft = 0.012 + t * 0.11;
        lit *= smoothstep(-soft, soft, dist);
    }
    return lit;
}

// Darkening of the floor close to what stands on it.
fn contact(p: vec3f) -> f32 {
    var open = 1.0;
    for (var i = 0u; i < 4u; i++) {
        let c = frame.contacts[i];
        if (c.b.w <= 0.0) { continue; }
        let ab = c.b.xyz - c.a.xyz;
        let h = clamp(dot(p - c.a.xyz, ab) / max(dot(ab, ab), 1e-5), 0.0, 1.0);
        let d = length(p - c.a.xyz - ab * h);
        open *= 1.0 - c.b.w * exp(-d * d / (c.a.w * c.a.w));
    }
    return open;
}

fn fresnel(f0: f32, cosine: f32, rough: f32) -> f32 {
    let m = clamp(1.0 - cosine, 0.0, 1.0);
    let m2 = m * m;
    return f0 + (max(1.0 - rough, f0) - f0) * m2 * m2 * m;
}

// GGX with its own roughness along the tangent and across it, times the visibility term.
fn specular(n: vec3f, t: vec3f, b: vec3f, v: vec3f, l: vec3f, at: f32, ab: f32) -> f32 {
    let nl = dot(n, l);
    if (nl <= 0.0) { return 0.0; }
    let h = normalize(v + l);
    let nv = max(dot(n, v), 1e-4);
    let th = vec3f(dot(t, h) / at, dot(b, h) / ab, dot(n, h));
    let q = dot(th, th);
    let dterm = 1.0 / (PI * at * ab * q * q);
    let sv = nl * length(vec3f(at * dot(t, v), ab * dot(b, v), nv));
    let sl = nv * length(vec3f(at * dot(t, l), ab * dot(b, l), nl));
    return dterm * 0.5 / max(sv + sl, 1e-4) * nl;
}

fn hash1(x: f32) -> f32 {
    return fract(sin(x * 91.3458) * 47453.5453);
}

// What a record looks like at radius `r` (1 is the rim): how rough across and along the grooves,
// and how much of them there is. `w` is the size of a pixel in the same unit.
fn grooves(r: f32, w: f32) -> vec4f {
    var across = 0.42;
    var along = 0.13;
    // Fine grooves and the small differences between them, faded out before they flicker.
    let fine = clamp(1.0 - w * 260.0, 0.0, 1.0);
    let coarse = clamp(1.0 - w * 70.0, 0.0, 1.0);
    let cell = floor(r * 70.0);
    let blend = smoothstep(0.0, 1.0, fract(r * 70.0));
    let n1 = mix(hash1(cell), hash1(cell + 1.0), blend) - 0.5;
    let n2 = sin(r * 1500.0);
    across += n1 * 0.09 * coarse + n2 * 0.03 * fine;
    // Smooth rings: the gaps between songs, the run-out and the rim.
    let aa = max(w, 0.0015);
    var smooth_ring = 0.0;
    smooth_ring += 1.0 - smoothstep(0.0035, 0.0035 + aa, abs(r - 0.555));
    smooth_ring += 1.0 - smoothstep(0.0035, 0.0035 + aa, abs(r - 0.69));
    smooth_ring += 1.0 - smoothstep(0.0035, 0.0035 + aa, abs(r - 0.835));
    smooth_ring += 1.0 - smoothstep(0.395, 0.395 + aa, r);
    smooth_ring += smoothstep(0.962, 0.962 + aa, r);
    let s = clamp(smooth_ring, 0.0, 1.0);
    // The grooves also show as rings of lighter and darker black.
    let ring = 1.0 + (n1 * 0.5 * coarse + n2 * 0.12 * fine) * (1.0 - s);
    return vec4f(mix(across, 0.11, s), mix(along, 0.11, s), 1.0 - s, ring);
}

@fragment
fn mesh_fs(in: VOut, @builtin(front_facing) front: bool) -> @location(0) vec4f {
    let d = draws[in.draw];
    let kind = i32(d.surf.w + 0.5);
    let texel = textureSample(tex, tex_samp, in.uv);
    // Derivatives have to be taken before any branch.
    let radius = length(in.uv * 2.0 - 1.0);
    let radius_w = fwidth(radius);
    let mirrored = d.extra.z > 0.5;
    var base = texel.rgb * d.color.rgb;
    let screen = in.pos.xy * frame.viewport.zw;

    if (kind == KIND_GLOW) {
        var c = base * (1.0 + d.extra.x);
        if (mirrored) { c = mix(backdrop(screen), c, exp(-max(in.world.y - d.extra.w, 0.0) * 2.2) * 0.55); }
        return vec4f(c, 1.0);
    }

    var eye = frame.eye.xyz;
    if (mirrored) { eye.y = 2.0 * d.extra.w - eye.y; }
    let v = normalize(eye - in.world);
    var n = normalize(in.normal);
    if (dot(n, v) < -0.05) { n = -n; }
    var t = normalize(in.tangent - n * dot(in.tangent, n));
    var b = cross(n, t);
    let skip = u32(d.extra.y + 0.5);
    var rough = d.surf.x;
    var f0 = d.surf.y;
    var at = max(rough * rough, 0.02);
    var ab = at;
    var bent = n;

    var sheen = 1.0;
    if (kind == KIND_VINYL) {
        // The edge of the record is rounded and catches the lights behind it.
        let out_of = in.world - d.model[3].xyz;
        let outward = normalize(out_of - n * dot(out_of, n));
        n = normalize(n + outward * smoothstep(0.978, 1.0, radius) * 1.6);
        t = normalize(t - n * dot(t, n));
        b = cross(n, t);
        bent = n;
        let g = grooves(radius, radius_w);
        sheen = g.w;
        ab = max(g.x * g.x * 2.2, 0.02);
        at = max(g.y * g.y * 2.2, 0.012);
        rough = g.y * 1.3;
        // Stretch the reflection of the room across the grooves, as they do.
        let across_dir = cross(b, v);
        let stretched = normalize(cross(across_dir, b));
        bent = normalize(mix(n, stretched, d.surf.z * g.z * 0.8));
    }

    var lit = key_shadow(in.world, skip);
    let nv = max(dot(n, v), 1e-4);
    let l = frame.key_dir.xyz;
    let r = reflect(-v, bent);
    let f = fresnel(f0, nv, rough);
    // Light from all around, brighter from above.
    let ambient = mix(vec3f(0.035, 0.03, 0.035), vec3f(0.11, 0.13, 0.19), 0.5 + 0.5 * n.y);

    var diffuse = base * (ambient + frame.key_color.rgb * frame.key_dir.w * max(dot(n, l), 0.0) * lit / PI
        + frame.rim_color.rgb * frame.rim_dir.w * max(dot(n, frame.rim_dir.xyz), 0.0) / PI);
    var spec = frame.key_color.rgb * frame.key_dir.w * specular(n, t, b, v, l, at, ab) * lit * f
        + frame.rim_color.rgb * frame.rim_dir.w * specular(n, t, b, v, frame.rim_dir.xyz, at, ab) * f;
    var env_occ = 0.55 + 0.45 * lit;
    var alpha = d.color.a;

    if (kind == KIND_FLOOR) {
        let near = contact(in.world);
        diffuse *= near;
        // Seen flat against the light, a smooth floor would flare up. The mirrored draws already shine in it.
        spec = min(spec * 0.12, vec3f(0.08)) * near;
        env_occ *= near;
    }
    var reflection = environment(r, rough) * f * env_occ;
    // The studio's lamps would turn a dark floor grey from some sides.
    if (kind == KIND_FLOOR) { reflection *= 0.35; }
    var shine = (spec + reflection) * sheen;
    // Grooves seen edge-on would flash white.
    if (kind == KIND_VINYL) { shine = shine / (1.0 + shine * 0.9); }
    var c = diffuse * (1.0 - f) + shine + base * texel.a * d.extra.x;

    if (kind == KIND_FLOOR) {
        // The floor gives way to the mirrored draws under it and fades into the studio far out.
        let far = smoothstep(2.2, 6.5, length(in.world.xz));
        c = mix(c, backdrop(screen), far);
        alpha = mix(1.0 - frame.post.w * (0.45 + 0.55 * fresnel(0.15, nv, 0.0)), 1.0, far);
    }
    if (mirrored) {
        // Fainter the higher above the floor.
        let height = max(in.world.y - d.extra.w, 0.0);
        c = mix(backdrop(screen), c, exp(-height * 1.7) * 0.9);
    }
    return vec4f(c * alpha, alpha);
}

// ---------------------------------------------------------------- full screen passes

struct FOut {
    @builtin(position) pos: vec4f,
    @location(0) uv: vec2f,
}

@vertex
fn full_vs(@builtin(vertex_index) i: u32) -> FOut {
    let p = vec2f(f32((i << 1u) & 2u), f32(i & 2u));
    var out: FOut;
    out.pos = vec4f(p * vec2f(2.0, -2.0) + vec2f(-1.0, 1.0), 0.0, 1.0);
    out.uv = p;
    return out;
}

@fragment
fn backdrop_fs(in: FOut) -> @location(0) vec4f {
    return vec4f(backdrop(in.uv), 1.0);
}

@group(1) @binding(2) var glow_tex: texture_2d<f32>;

fn taps(uv: vec2f, o: vec2f) -> vec3f {
    return (textureSampleLevel(tex, tex_samp, uv + vec2f(-o.x, -o.y), 0.0).rgb
        + textureSampleLevel(tex, tex_samp, uv + vec2f(o.x, -o.y), 0.0).rgb
        + textureSampleLevel(tex, tex_samp, uv + vec2f(-o.x, o.y), 0.0).rgb
        + textureSampleLevel(tex, tex_samp, uv + vec2f(o.x, o.y), 0.0).rgb) * 0.25;
}

// The first step keeps only what is brighter than white.
@fragment
fn bright_fs(in: FOut) -> @location(0) vec4f {
    let c = taps(in.uv, 0.5 / vec2f(textureDimensions(tex)));
    let peak = max(c.r, max(c.g, c.b));
    let keep = clamp((peak - 1.0) / max(peak, 1e-4), 0.0, 1.0);
    // One very bright pixel must not flash.
    return vec4f(min(c * keep, vec3f(8.0)), 1.0);
}

@fragment
fn down_fs(in: FOut) -> @location(0) vec4f {
    return vec4f(taps(in.uv, 1.0 / vec2f(textureDimensions(tex))), 1.0);
}

// Added onto the next larger step by the blend of its pipeline.
@fragment
fn up_fs(in: FOut) -> @location(0) vec4f {
    return vec4f(taps(in.uv, 1.0 / vec2f(textureDimensions(tex))), 1.0);
}

// Khronos PBR Neutral: leaves colours as they are and only rolls off the highlights.
fn tonemap(color: vec3f) -> vec3f {
    let start = 0.76;
    let x = min(color.r, min(color.g, color.b));
    let offset = select(0.04, x - 6.25 * x * x, x < 0.08);
    var c = color - offset;
    let peak = max(c.r, max(c.g, c.b));
    if (peak < start) { return c; }
    let d = 1.0 - start;
    let new_peak = 1.0 - d * d / (peak + d - start);
    c *= new_peak / peak;
    let g = 1.0 - 1.0 / (0.15 * (peak - new_peak) + 1.0);
    return mix(c, vec3f(new_peak), g);
}

@fragment
fn finish_fs(in: FOut) -> @location(0) vec4f {
    let hdr = textureSampleLevel(tex, tex_samp, in.uv, 0.0).rgb;
    let glow = textureSampleLevel(glow_tex, tex_samp, in.uv, 0.0).rgb;
    var c = tonemap((hdr + glow * frame.post.y) * frame.post.x);
    let q = in.uv - 0.5;
    c *= 1.0 - frame.post.z * smoothstep(0.25, 0.75, dot(q, q) * 2.0);
    // Noise of one step of the stored picture, against bands in dark gradients.
    let noise = fract(52.9829189 * fract(dot(in.pos.xy, vec2f(0.06711056, 0.00583715)))) - 0.5;
    let s = max(c, vec3f(0.0));
    let enc = select(1.055 * pow(s, vec3f(1.0 / 2.4)) - 0.055, s * 12.92, s <= vec3f(0.0031308)) + noise / 255.0;
    let e = clamp(enc, vec3f(0.0), vec3f(1.0));
    let lin = select(pow((e + 0.055) / 1.055, vec3f(2.4)), e / 12.92, e <= vec3f(0.04045));
    return vec4f(lin, 1.0);
}

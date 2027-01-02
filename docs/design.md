# The design of the app

How BloodLabel looks, moves and speaks. The package `app` (#8) is built from this page. Built so far: the frame, the player bar, the roster, the band page with its line-up and songs as lists, "Add a member" and editing a member, "Sign a new band" and "Edit band", the first start and Settings, with the choice of who writes the lyrics, and [All songs](#all-songs) with the Suno link and the download. The writer suggests the main style of a band and writes the lyrics in [Create music](#create-music). Adding files has the button, dropping files onto the window and the dialog, [releases](#releases) have their list and their form, and [deleting](#deleting-and-the-trash) has Undo and the trash. Not built yet: the song page, the versions and details of "Create music" (see [Create music](#create-music)), removing a member and "Hear the voice".

The owner approved the screens on 2026-12-30: roster, empty roster, new band, band page and song page in the [mockups](https://claude.ai/artifact/MMQU17NHLmFcXBWW6aHCzi), and "Create music", "Add a member", Settings and first start in [BloodLabel app screens](https://canva.link/zgy8wk7fzu3ikwv) (both private). The list of all songs and adding files were approved the same day in [the song list screens](https://claude.ai/artifact/NRKV5MuXrjgdRVncfMZLW3) (private), see [All songs](#all-songs). Where they and this page differ, this page wins, see [Differences](#differences-from-the-approved-pictures). Every band, person and song in the pictures is a placeholder: **the app never shows sample data**.

## Theme

All looks come from BloodTheme's package `theme`, at the commit that `ui.sh` names. The theme is **Vein, dark** until the user picks another one.

- Save `id` and mode (`"dark"`, `"light"`) in the settings. `theme.find(id)` gives the theme, `theme.all()` the list to choose from.
- Always read the field: `space.m`, not 16. The numbers on this page are Vein's, to check against. **[app]** marks a value that the package does not have: keep these together in one place of `app`.
- No light frames: a button, field, chip or badge stands out by its fill. Edges are dark (`line`) or carry a colour.
- Controls are flat: no gradients, highlights, bevels or lit edges. Depth and materials exist only inside a 3D scene (`scene`). No approved screen shows a scene yet; its place comes with #11.

| Palette field | Dark | Light | Used for |
|---|---|---|---|
| `bg` | `#161718` | `#f6f7f8` | the page |
| `side`, `side_text`, `side_quiet` | `#1b1c1e` `#f2f3f4` `#a9adb3` | `#fcfcfc` `#202225` `#60646c` | side bar, top bar, player bar and their texts |
| `panel` | `#202022` | `#ffffff` | cards, dialogs, messages, fields, buttons, empty tracks |
| `raised` | `#27272a` | `#f2f3f6` | hovered or selected |
| `line` | `#2a2b2f` | `#edeef1` | dividers, card edges, edge of a disabled control |
| `text`, `quiet` | `#f2f3f4` `#a9adb3` | `#202225` `#60646c` | text, less important text |
| `accent`, `on_accent` | `#e01e37` `#ffffff` | `#d81a33` `#ffffff` | the one main button, what is switched on, progress |
| `accent_text` | `#ff6b78` | `#b3122a` | accent as text, and the edge of selected or switched-on parts and focus |
| `ok`, `warn`, `bad` | `#5fbf8a` `#e3b05a` `#f0843c` | `#1a7044` `#855600` `#a8430c` | status only, never decoration |

- On `side`, use `side_text` for every edge that is `accent_text` elsewhere, and `side_quiet` instead of `quiet`. In light mode `side`, `bg` and `panel` are nearly the same, so bars and cards need their `line`.
- `side_text` and `side_quiet` are only for `side`. In Arterial and Rescue light the bars are dark and `raised` is light, so an item on `raised` (selected or hovered) takes `text` and `quiet` there. The rule for every theme: take the pair whose quiet colour contrasts more with the fill.
- `bad` on `side`: where it has less than 4.5:1, use `side_text`. The icon beside it still says that something failed. The play button gets an edge in `side_text` where `accent` has less than 3:1 on `side`.
- Main button **[app]**: hovered `accent` moved 12% towards black (`#c51a30`, light `#be172d`), pressed 24% (`#aa172a`, `#a41427`). In other themes: towards black or white, whichever contrasts more with `on_accent`; towards `on_accent` if `accent` is within 1.9:1 of that. Behind a dialog: black at 55% **[app]**.

| `design` field | Vein | Used for |
|---|---|---|
| `space` | `xs` 4, `s` 8, `m` 12, `l` 16, `xl` 24 | below |
| `corners` | `small` 6, `medium` 10, `large` 14 | tags; buttons, fields, chips, cards, messages; dialogs |
| `line_width`, `card_line` | 1, `true` | all edges, unless said otherwise |
| `control_height` | 36 | buttons, fields, chips, play button, one-line nav items |
| (`dark_shadows`, `light_shadows`) | `card`: y 1, blur 6, 30% / 8%. `window`: y 8, blur 28, 45% / 14% | cards; dialogs, menus, messages |

## Type

`design.fonts`: Inter 400 (`text`), Inter 600 (`heading`, `small_heading`), JetBrains Mono 400 (`code`). X-ray uses Atkinson Hyperlegible instead of Inter. The files come with the package in `fonts/`; ship them and their `-OFL.txt` files next to the program. If one cannot be loaded, use its `system` font. Choose heading fonts with `theme.heading_font` and `theme.small_heading_font`.

| Style | Size | Line | Font | Used for |
|---|---|---|---|---|
| Page title | `h1` 26 | 1.15 **[app]** | `heading` | one per page |
| Title | `h2` 20 | 1.15 | `heading` | sections, dialogs, the name "BloodLabel." |
| Small title | `h3` 17 | 1.15 | `small_heading` | cards, steps, settings groups |
| Text | `body` 14 | `line_height` 1.5 | `text` | normal text, placeholders |
| Label | `body` 14 | 1.5 | `small_heading` | buttons, field labels, names in lists |
| Small | `small` 13 | 1.5 | `text` | second lines, hints, errors |
| Tag | `small` 13 | 1.5 | `small_heading`, `std.text.upper` | genre and page tags |
| Time | `small` 13 | 1.5 | `code` | times in the player bar, so digits do not jump |

- Only weights 400 and 600 exist. Two-line items in the side bar and the player bar use line height 1.3 **[app]**. `large` (15) is not used yet.
- Text blocks are at most 620 wide **[app]**. Text is left-aligned; only empty states are centred. Names that are too long end in "…", and a tooltip shows them in full.

## Controls

`ui.kit` cannot be used as it is: it takes only its own dark or light palette and fixed heights. Build the parts below from `v.button_box`, `v.text_field`, `v.editor`, `v.canvas` and `ui.Style`, and take BloodTheme's own controls once they exist.

| Part | Rest | Hover, pressed | On, error, disabled |
|---|---|---|---|
| Main button | fill `accent`, text `on_accent`, padding `m` | see Theme | disabled: like the button |
| Button | fill `soft` (`panel` with 8 % of `text`), no edge, text `text`, padding `m` | fill `soft` with 15 % | disabled: text `quiet`, edge `line`, no hover |
| Danger button | text and edge `bad`, fill `panel`, never filled | fill `raised` | |
| Chip | like the button | fill `soft` with 15 % | on: fill `accent`, text `on_accent` |
| Choice card | fill `panel`, no edge, padding `m`, radio 20 round | fill `raised` | on: edge `accent_text` 2 wide, radio `accent` with a dot of 8 in `on_accent` |
| Field | fill `soft`, no edge, padding 8 × 12, placeholder `quiet` | fill `soft` with 15 % | error: edge `bad`, below it the reason in `bad`, small |
| Switch | 52 × 30, round, fill `panel` with 20 % of `text`, no edge, knob 22 `quiet` | 28 % | on: fill `accent`, knob `on_accent` |
| Tag | fill `soft`, corners `small`, padding 0 × 8 | none, not a control | |
| Badge | round: 28 side bar, 44 member, 56 band card. Initials, label style | none | |
| Menu | `panel`, edge `line`, corners `medium`, window shadow, padding 6, items as high as controls | item `raised` | chosen item: check mark |

- **Badge colour:** the first of the band's `colours` in `artist.json`, with black or white initials, whichever contrasts more. Without a colour: fill `soft` with 15 %, initials `text`. No edge.
- **Progress** (`.CalmLiquid`): track 16 high, round, fill `panel`, edge `accent_text`. The fill is flat `accent`, its front a wave 5 high that moves 1.6 rad/s, with a second wave behind it (`accent` halfway to `panel`) **[app]**. It moves only while something plays or loads and the window is visible; paused means still.
- **Waiting** (`.SwayingGlass`): a round glass of 72 with flat `accent` that sways, ring `quiet` 2.5 **[app]**. Show it only after 300 ms and always with a text. Inside a row or button, use the text alone.
- Icons: 16 or 20, in the colour of the text next to them. An icon without text needs an accessible name and a tooltip.

## Motion

`design.motion`: `press_ms` 90, `switch_ms` 180, `open_ms` 240, `move_ms` 300, `curve` bezier (0.30, 0.70, 0.20, 1.00), `open_distance` 8, `press_scale` 98.

| What | How | Time |
|---|---|---|
| Press of any button | scale to `press_scale` and back | `press_ms` |
| Hover, chip, radio, switch, nav selection | colour changes, knob slides | `switch_ms` |
| Dialog, menu and message open | fade in and rise `open_distance` | `open_ms` |
| They close | fade out only, faster than they came | `switch_ms` |
| Messages and cards make room | slide to the new place | `move_ms` |
| Another page, another theme, light or dark | the new page fades in, all colours fade | `switch_ms` |
| Focus ring, typing, scrolling to focus | at once | 0 |

- A reversed movement starts from where the part is now. Input is never blocked by a movement.
- `ui` moves styles with springs and cannot take the curve. Use `motion.curve_window` with `.Bezier` and the frame time. Where only a spring fits, use `motion.Spring { duration: ms / 1000, bounce: 0 }`.

**Less motion** (a setting, off at first; `ui` cannot read the setting of the system): `ui.MotionPref.Reduced`, `open_distance` 0, `press_scale` 100, `move_ms` 0. Only colours and fades stay, and another page or theme is there at once. The progress of the player stands still and still shows the position, the glass stands still, and 3D scenes stand still (`docs/scene.md`).

## Layout

Sizes are in points. **[app]** applies to all of them, unless a field is named.

- **Window:** starts at 1280 × 800, smallest 1000 × 700 (`Window.set_min_size`), without the window bar. A desktop may ignore that, so nothing may break below it; the page scrolls.
- **Window bar:** on a computer the app takes the system's frame away and draws BloodTheme's `controls.window_bar`, as high as its bar with tabs (52), above everything, dialogs too: the window can always be moved, minimized and closed. With the side bar, the side bar reaches the top of the window: its head holds the button of the window menu, and the button that folds it stands where the bar over the page begins (on macOS, where the buttons of the system lie over the side bar, the menu button stands there too, before it). The bar over the page has "BloodLabel." (`h2`, the dot in `accent`) in the middle of the window and the window buttons at its end; without the side bar the bar holds the menu button and the window buttons, and the name stays in the top bar. An empty part of the bar moves the window, a double click maximizes. Closing asks first about a new band that would be lost. On macOS the system's buttons stay at the top left, above the side bar. Where the frame cannot be taken away, the system keeps its title bar.
- **Logo:** a record with a drop (`app/logo.blood`), in its own colours in every theme, before the name, as large as the letters. The window bar shows the name without it. It moves as on the websites of the apps: once when the app starts (1.6 s), and in rounds of 4 s while the mouse is on the logo or the name; a round that began is finished. With less motion it rests.
- **Window menu:** BloodTheme's `controls.window_menu`, opened by the button at the top left or F10, not while a dialog is open. The keyboard starts in its search; Up and Down mark an entry, Enter picks it, Tab changes the group, Escape or a press beside it closes. Groups: File (new band, add files, Suno link, Settings, Quit with Ctrl+Q), View (fold the side bar), Go to (Label roster, All songs, Trash), Window (minimize, maximize), Help (licences). An entry that could do nothing is left out, and so is an empty group.
- **Frame:** the player bar (72 high) spans the bottom. Above it, from a window width of 1100, the side bar (280 wide unless dragged) and the page; below 1100 the top bar (64 high) and the page under it.
- **Side bar:** padding `m`, gaps `s`, `line` on its right. Its edge is dragged (BloodTheme's `side_handle`) between 220 and 420 wide, 280 at first, and the width is kept; dragged under half way to folded it folds. A name too long for it fades out (`faded_text`). From the top: "BloodLabel." (`h2`, the dot in `accent`; smaller in a theme whose heading is too wide for the place), Label roster with the number of bands at the right, the small heading "Bands", the bands, "+ Sign a new band" ("+ New band" where the long text does not fit, on the last card of the roster too), at the bottom a card when a new version is ready ("New version ready", "Starts after a restart.", **Restart**; on `raised`, corners `medium`), Trash, Settings, and below it the version in small text ([version](version.md)). Only the list of bands scrolls (`v.list`, works with 200). Every item is one line, 36 high, with its sign or badge (28) first, corners `medium`. Overview and All songs show their number at the right; a band shows badge and name, and "genre · 3 members" or "genre · Solo" on hover. Hovered and selected: `raised`, without an edge.
- **Top bar:** the same parts in one row, padding `l`, `line` below: name, Label roster, "Bands ▾" (a menu, 320 wide, up to 60% of the window high, only when there are bands), "+ Sign a new band", and Settings at the right.
- **Page:** padding `xl`, gaps `l`, left-aligned. Forms, Settings and first start are at most 936 wide, pages with cards 1568. Card columns: (width + 16) / 316, rounded down, 1 to 5. That is 2 at a window of 1100, 3 at 1280.
- **Page header:** tag (if any), title, one line in `quiet`, gaps `s`; buttons on the right at the bottom, wrapping below the text if there is no room. Then `m` and a line in `text`.
- **Roster with bands:** below the header three numbers (`h1`, `accent_text`, a label under each, gaps 40), then "Roster" (`h2`) and a card per band: badge, name (`h3`), genre tag, about text, members, and the button "Open band". The last card adds a band.
- **Edit band:** a button beside the header of the band page (on a phone below it) opens the form of "Sign a new band", filled in, with "Save". The folder of the band gets the new name, except while one of its songs is in the player, being downloaded or can still be brought back with "Undo". Closing asks first if a change would be lost.
- **Badge colour:** the last part of both forms of a band: the badge as it will look, BloodTheme's `colour_swatches` with seven colours, and a field for any other one as `#rrggbb`. A second press on the chosen colour takes it off. A colour that is none is not saved. The arrows move among the samples and choose. The first colour in `artist.json` is the one shown and changed, further ones stay.
- **Logo:** below the badge colour in the form of a band that exists: "Logo", one line, "Choose a picture" / "Bild wählen" and, once there is one, "Remove logo" / "Logo entfernen". The picture is a PNG or JPEG of at most 16 MB, chosen in the system's file dialog; it is saved as `logo.png` of the band, at most 1024 pixels, at once and without the Save of the form. Every badge of the band then shows it, whole and cut round, instead of the initials. Without a file dialog the app says so. The trash shows initials.
- **Band page, line-up:** "Line-up" (`h2`), one line in `quiet`, then cards in the same columns as the roster: `controls.profile_card` with badge, name, role, up to three lines of the story, the voice in `accent_text` and the button "Edit". The last card adds a member.
- **Add a member:** a dialog (700 wide, on a phone the whole window): name, the role as chips (Vocals preselected), for a singer "Female"/"Male", the tone as chips and a field for the voice, then a field for the story and the card as it will look. Vocals and tone can stay empty. "Edit" opens the same form filled in. Closing asks first if something written would be lost.
- **Player:** BloodTheme's `controls.player_island`, at the commit that `ui.sh` names. It is 72 high, floats above the bottom edge over the page, which goes on below it down to the edge and can be scrolled clear of it, and is only there while a song is loaded. While nothing plays it is small: the play button, title and band. While a song plays it is wide and shows the progress. The arrow at its end changes that by hand: hidden while a song plays is kept for the next start, shown while nothing plays lasts until the song goes on. Wide: round play or pause button in `accent`, title and band, position, progress, length. The progress follows the theme. It follows `Player.moment` by `State`: `Idle`, `Playing`, `Paused`, `Waiting` (the text "Loading"), `Ended` (play again, position 0), `Failed` (the reason in `bad`). The player's own sentences are English only, so `app` translates them by `Problem` case. Only songs with sound on disk can play. Others open in the browser at Suno and never show a play button. Without a speaker the song waits, and a message says so.
- **Dialog:** centred, 700 wide for forms, 440 for questions, at least 24 to every window edge, corners `large`, edge `line`, window shadow, padding `l`, gaps `m`. Title `h2` and one line, content, then Cancel on the left and the action on the right. If it is too high, the content scrolls and the buttons stay. Never two dialogs on top of each other.
- **Volume:** at the end of the wide island, from 480 wide, a speaker turns the sound off and on, and so does M while no field has the keyboard. While the mouse is on it, BloodTheme's `controls.volume_card` stands above it with an upright fader. The wheel and Up and Down on the speaker move by 5, and the card shows for a moment. Moving the fader turns the sound on. The volume is kept in the settings, the silence is not. The gain is the square of the fader, closer to what the ear hears.
- **Music waves:** BloodTheme's `MusicPlayer.waves` around the island follow the ranges of tones that `player.Moment` measures, before the volume, so they also move while the sound is off. The settings choose between off, fine, breath, mist, glow, northern lights and cover colours, 25 to 100 % opacity, and calm, medium or strong; at first fine, 50 % and strong. The colours of a cover are its up to four strongest hues; a song without a cover gets the accent colours. In a pause the waves sink back, and with less motion there are none.
- **Mascot:** BloodTheme's `controls.bloody` stands above the right end of the island, or in the corner of the page without one, under everything that opens. He follows the mouse a little, avoids it and never takes a click. He dances to the same ranges of tones as the waves, says the comments that pop up in place of their card, and has hearts for eyes while a loved place plays and when a heart is set. He is on every page from 600 wide, not in the first start and not over a dialog. "Bloody" in the settings turns him off, and then comments pop up as cards again. With less motion he stands still. While he rests he asks for about 30 pictures a second, asleep for 20.
- **Marks in the player:** the wide island has a line above the progress with the comments and hearts of the version that plays: a bubble for a comment, a bubble with a heart if it is loved too, a heart for a loved place without words, and a bar below the sign for a part. See [Comments in the player](#comments-in-the-player).
- **Message:** has its own place between the page and the player bar, so it never covers a control: the page gets lower, with a `line` where it ends. In the first start this place is above Skip and Finish, which do not move. At most 3 messages stand side by side, on the right with the newest last, each up to 340 wide, 16 from the edges and `s` apart. Padding 12 × 16, edge and icon in `ok`, `warn` or `bad`, text in `text`. `ok` leaves after 4 s, with "Undo" after 10 s, not while hovered. `warn` and `bad` stay until closed. A message that is still there is not shown twice, it fades in again. What belongs to one field or row is written there, not in a message.

## On a phone

A window narrower than 600 points has its own layout, approved by the owner on 2026-12-31 in [the phone screens](https://claude.ai/artifact/XeMyrKMFB6Xep49rKQZgKn) (private). Wider windows are as above. **[app]** applies to all sizes here.

- **Frame:** a top bar (56 high, `side`), the page, the player and three tabs. The top bar holds "BloodLabel.", on the page of a band an arrow with "Label roster" / "Übersicht" instead. The tabs (72 high) are Label roster, All songs and Settings, each with an icon over its name; the selected one is `raised`, without an edge. There is no side bar, no menu of bands and no second button for a new band.
- **Whole screen:** the app has no bar of Android above or below it. The navigation bar comes with a swipe from the edge and goes again by itself. Beside a camera in the top edge is an empty strip in `side`, and everything else starts below it (`App.top_inset`).
- **App icon:** a drop in the red of Vein with a record in it, on anthracite (`android/res`).
- **Back key:** Android's back key closes the topmost menu or dialog, else leads to the roster. On the roster it leaves the app.
- **Page:** padding `m`. The title is 28. The button of a header fills the line.
- **Roster:** title, the three numbers in one line with their words beside them, "Sign a new band" over the whole width, "Roster", then one card per line. The whole card opens the band, so it has no button, and its text has two lines.
- **All songs:** the header and the filters scroll away with the list, because the list would have no room below them. Rows and filter bar are BloodTheme's narrow ones: a row has no column names, its source and second line stand under the title, then the length or the format, the link and the bin. The chips of the filters stand in two or three columns.
- **Player:** the same BloodTheme bar as on a computer, 72 high. On a narrow bar "Loading" moves under the title and the two times can drop; a screen reader still hears both. The first start has none.
- **New band:** fills the window, with a cross at the top and Cancel and Sign band at the bottom. Other dialogs are as on a desktop; the themes stand in one column.
- **Messages:** one below the other, over the whole width.
- **First start:** two steps, Connect Suno and the writer. The label lives in the folder of the app, so there is no folder to choose, neither here nor in Settings. A button stands below the text of its card or row.
- **Writer:** "I write them" or Claude. A phone has no model of its own.
- **Texts** that speak of "this computer" say "this phone":

| Place | English | German |
|---|---|---|
| First start, line | Two steps. You can change all of it later in Settings. | Zwei Schritte. Du kannst alles später in den Einstellungen ändern. |
| Settings, line | Everything here stays on this phone. | Alles hier bleibt auf diesem Handy. |
| All songs, line | {n} songs, {m} with sound on this phone. | {n} Songs, {m} davon mit Ton auf diesem Handy. |
| Who writes the lyrics | You, or Claude with your own key. | Du oder Claude mit deinem eigenen Schlüssel. |
| Claude key | Kept in the keyring of this phone. Your request goes to Anthropic, which bills it. | Liegt im Schlüsselbund dieses Handys. Deine Anfrage geht an Anthropic und wird dort verrechnet. |
| Signing in to Suno [app] | Agree in your browser, then come back here, even if the page there keeps loading. | Stimm im Browser zu und komm dann hierher zurück, auch wenn die Seite dort noch lädt. |
| The sign-in cannot be kept [app] | This phone cannot keep the sign-in. You sign in again after each start. | Dieses Handy kann die Anmeldung nicht behalten. Du meldest dich nach jedem Start neu an. |
| The sign-in was not removed [app] | The sign-in could not be removed from this phone. Try to sign out again. | Die Anmeldung liess sich nicht von diesem Handy entfernen. Versuch nochmal, dich abzumelden. |

The last three depend on the system and not on the width: a narrow window on a computer keeps the texts of a computer. The address of a sign-in is always shown on a phone, with "Open browser" * / "Browser öffnen" instead of "Copy", see [suno.md](suno.md#on-a-phone).

## Systems

What can be done at all is a matter of the system, not of the width of the window (`app/platform.blood`). Songs show on every system, whatever they were made with.

| Part | Computer | Android | iOS |
|---|---|---|---|
| Choosing the label folder | yes | no | no |
| Lyrics from a model on the same machine | yes | no | no |
| Making songs in FL Studio (#98, not built yet) | yes | no | no |

An Android tablet draws the desktop layout, but offers what a phone offers, and its texts say "this phone". Sound on Android is not built yet (#155). There is no iOS build yet.

## Keyboard and focus

- Everything works without a mouse. Tab goes through side bar, page header, page and player bar, in the order on the screen. F6 and Shift+F6 jump between these areas.
- One Tab stop each, then arrow keys, Home and End: the list of bands, a row of chips, a group of choice cards, a menu.
- Enter or Space presses, and Enter in a one-line field of a dialog presses its action. In the progress of the player bar, Left and Right move 5 s, Home and End go to the start and end. Escape closes the topmost menu or dialog. If text would be lost, it asks first. Closing the window asks the same question, and Discard then closes it. "Restart" after an update asks it too.
- Shortcuts: Ctrl+N opens "Sign a new band", Ctrl+, opens Settings. Space plays or pauses when no control or field has the focus.
- A dialog takes the focus to its first field, or to the safe button of a question, keeps it inside, and gives it back when it closes. After deleting, the focus goes to the next item, else to the one before, else to the button that adds.
- **Focus ring [app]:** 2 wide, 2 away from the part, `accent_text`, on the bars `side_text`, only for keyboard focus and in fields. `ui` draws its own ring (1.5, in its own text colour) around the part named in `focus_for` and cannot take a colour. So leave `focus_for` out and draw the ring in `app`. If that does not work, `ui`'s ring is fine: it is readable in both modes.

## Contrast

Text needs 4.5:1, edges and marks that carry meaning 3:1, in every theme and both modes. `app/look_tests.blood` checks the pairs that the app draws. BloodTheme tests its text colours on `bg`, `panel` and `raised`. Vein's lowest values, computed from the package, dark / light: `on_accent` on `accent` 4.76 / 5.10, `quiet` on `raised` 5.40 / 4.79, `accent_text` on `raised` 5.07 / 5.52, status colours on `raised` 5.37 / 4.82. `accent` on `panel` is 3.53 / 5.10: enough for a fill, not for text.

- Never write text in `accent`, and never put `quiet` on a mixed colour. `line` is only 1.2 to 1.6:1: it divides, but never carries meaning. Colour is never the only sign. On, done and failed also have a dot, check mark, icon or word.

## Languages

English and German. The first start uses German if the language of the system is German, otherwise English; Settings changes it at once. Every text lies in one table with both languages, and a missing one fails a test.

- German says "du". None of the German texts here needs "ß", so they suit Switzerland too.
- An action keeps its name: "Sign band" leads to "{band} is signed". Sentence case. No exclamation marks, no apologies. An error says what happened and what to do.
- `{braces}` are filled in. One and many are separate texts ("1 band", "2 bands"). Folders are shown with `~` for the home folder. User names and genres are not translated. German is up to 60% longer: buttons grow with their text and never wrap or cut it, in no theme. `app/fonts_tests.blood` checks this with the real fonts.
- English texts are from the approved screens, except those marked *. All German texts are new.

## First start

Shown until the user presses Finish or Skip. No tag. The side bar has only its name, Label roster and Settings, both disabled. Three cards with gaps `m`, each with a round number of 40 (`accent`; when done `ok` with a check mark in `bg`), an `h3` title and a small line. Skip and Finish stay visible below the scrolling part.

| Place | English | German |
|---|---|---|
| Title, line | Set up your label / Three steps. You can change all of it later in Settings. | Richte dein Label ein / Drei Schritte. Du kannst alles später in den Einstellungen ändern. |
| 1 | Pick a folder / Bands, songs and lyrics are kept here: {folder} [Change folder] | Ordner wählen / Hier liegen deine Bands, Songs und Texte: {folder} [Ordner ändern] |
| 2 | Connect Suno / Suno makes the songs. You sign in in your browser, and songs use your credits. [Connect] | Mit Suno verbinden / Suno macht die Songs. Du meldest dich im Browser an, und Songs kosten deine Credits. [Verbinden] |
| 3 | Who writes the lyrics? / You can still change every line yourself. | Wer schreibt die Texte? / Du kannst trotzdem jede Zeile selbst ändern. |
| Choice | I write them: No account and no key needed. | Ich schreibe sie: Ohne Konto und ohne Schlüssel. |
| Choice | Claude: With your own key. You pay for what you use. | Claude: Mit deinem eigenen Schlüssel. Du zahlst, was du verbrauchst. |
| Choice | A model on this computer: Free, and nothing leaves this computer. | Ein Modell auf diesem Computer: Kostenlos, und nichts verlässt diesen Computer. |
| Below | Without Suno you can add bands and write lyrics, but not make songs. [Skip for now] [Finish] | Ohne Suno kannst du Bands anlegen und Texte schreiben, aber keine Songs machen. [Später] [Fertig] |

- Step 1 is done from the start, with `library.default_folder`. `ui` has no file dialog on Linux: use the desktop portal, and without it a dialog with a field for the path. The folder is created on Finish or Skip, not before.
- Step 1 also offers a label from Google Drive, on a desktop with the Google client file: "Already have a label in Google Drive? It can be fetched into this folder." [Fetch from Google Drive] / "Hast du schon ein Label in Google Drive? Es kann in diesen Ordner geholt werden." [Aus Google Drive holen]. The button opens the sign-in dialog, or, with an account that is signed in already, just notes the wish. Then: "Connected as {account}. When you are done here, this folder is synced with your label in Google Drive." [Disconnect] / "Verbunden als {account}. Wenn du hier fertig bist, wird dieser Ordner mit deinem Label in Google Drive synchronisiert." [Trennen]. The fetch starts after Finish or Skip, when the folder exists, and a message says so: "Your label is coming from Google Drive. Settings shows how far it is." If it fails, leaves files out or finds nothing, a message says so.
- Step 2 while waiting: button "Cancel", line "Waiting for your browser" * / "Warte auf deinen Browser". `SigningIn { opened: false }`: show the address with "Copy" * / "Kopieren". Signed in: no button, line "Connected." / "Verbunden.", and the line about Suno below disappears.
- Step 3 is done as soon as the user picks a card. "I write them" is preselected. Claude and the local model open the fields described under [Writer](#settings). A typed key is stored on Finish.
- Finish is never disabled, but stays on the page and marks a field that is needed and empty. Skip keeps the folder and an existing sign-in, with "I write them", and drops a typed key. Without internet everything but step 2 works.

## Settings

Changes apply at once, there is no Save button. The groups "Connections" / "Verbindungen" (Suno, Google Drive, writer, LANDR) and "Look and language" / "Aussehen und Sprache" (theme, less motion, language), each with an `h3` title and one card, then a card for the folder, and the group "App" with the version and, where an updater is configured ([version](version.md)), the row "Updates". A row is at least 66 high, padding 8 × 16, `line` between rows: name and small line on the left, one control on the right. For a switch, the whole row can be clicked.

| Place | English | German |
|---|---|---|
| Title, line | Settings / Everything here stays on this computer. | Einstellungen / Alles hier bleibt auf diesem Computer. |
| Suno | Connected. It makes the songs and uses your credits. [Sign out] | Verbunden. Suno macht die Songs und nutzt deine Credits. [Abmelden] |
| Suno, signed out | Not connected. You can add bands and write lyrics, but not make songs. * [Connect] | Nicht verbunden. Du kannst Bands anlegen und Texte schreiben, aber keine Songs machen. [Verbinden] |
| Title, line, with Drive connected | Your label is on this computer and in your Google Drive. | Dein Label liegt auf diesem Computer und in deinem Google Drive. |
| Google Drive, not connected | Not connected. Connect to keep your label in Google Drive, too. [Connect] | Nicht verbunden. Verbinde, damit dein Label auch in Google Drive liegt. [Verbinden] |
| Google Drive, connected | Connected as {account}. Up to date at {time}. [Sync now] [Disconnect] | Verbunden als {account}. Synchronisiert um {time}. [Synchronisieren] [Trennen] |
| Google Drive, without Drive | Signed in as {account}, but Drive is not connected. [Connect] [Sign out] | Angemeldet als {account}, aber Drive ist nicht verbunden. [Verbinden] [Abmelden] |
| Who writes the lyrics | You, Claude with your own key, or a model on this computer. [I write them] | Wer die Texte schreibt: Du, Claude mit deinem eigenen Schlüssel oder ein Modell auf diesem Computer. [Ich schreibe sie] |
| LANDR | Optional. Puts the finished files in order for LANDR. (switch, **off by default**) | Freiwillig. Ordnet die fertigen Dateien für LANDR. |
| Theme | Vein, dark [Change] | Vein, dunkel [Ändern] |
| Less motion | Keeps the 3D scenes still. (switch) | Weniger Bewegung: Die 3D-Szenen stehen still. |
| Language | English or German [English ▾] | Sprache: Englisch oder Deutsch [Deutsch ▾] |
| Label folder | {folder} [Change folder] | Label-Ordner: {folder} [Ordner ändern] |
| Version | {commit} · {day}, {time}, or Development version | {commit} · {day}, {time}, oder Entwicklungsversion |
| Side bar, below Settings | Version {commit} · {day}, or Development version | Version {commit} · {day}, oder Entwicklungsversion |
| Updates | Gets the newest version of BloodLabel. [Check for updates] | Holt die neuste Version von BloodLabel. [Nach Updates suchen] |
| Updates, checking | Checking for updates. You can keep working. (button greyed) | Sucht nach Updates. Du kannst weiterarbeiten. |
| Updates, nothing new | Up to date. Last checked at {time}. | Alles aktuell. Zuletzt geprüft um {time}. |
| Updates, new version | A new version is ready. It starts after a restart. [**Restart**] | Eine neue Version ist bereit. Sie startet nach einem Neustart. [**Neu starten**] |
| Updates, failed | The check failed. The old version stays. [Check for updates] | Die Prüfung ist fehlgeschlagen. Die alte Version bleibt. |

- **Google Drive:** desktop only, until the sign-in works on a phone (#146). The line says what happens or went wrong: comparing, "Syncing: {done} of {total}.", how many files were left out, or why the sync failed and what to do. While a sync runs, BloodTheme's progress bar below the row shows how far it is (a running piece while it compares) and "Sync now" is greyed and does nothing. The app syncs after connecting and on "Sync now". When it starts and after the label folder changes it syncs by itself only a folder that was synced before; for another one the line says that "Sync now" joins it with the label in Drive. Connecting opens BloodTheme's sign-in dialog, which waits for the browser and then says whether it worked; Cancel and Escape stop the sign-in. Closing the app ends a sync after the file it is busy with.
- **Writer:** the button names the current choice and opens a dialog with the three cards of the first start. The arrow keys choose, and the chosen card has its fields below it. **Done** takes over the choice, **Cancel** and Escape keep the old one.
  - Claude: a hidden field "Your Claude key" * / "Dein Claude-Schlüssel" (dots only; paste works, copy and cut do not), with "Kept in the keyring of this computer. Your request goes to Anthropic, which bills it." * / "Liegt im Schlüsselbund dieses Computers. Deine Anfrage geht an Anthropic und wird dort verrechnet." A typed key is stored on Done. Below the field: whether a key is stored, with "Remove key" / "Schlüssel entfernen", which acts at once and asks no question. A locked or silent keyring is named there, with "Try again". A key that the keyring did not take (locked, silent or none) is shown as "kept in memory only", with a sign and not a check mark, also after opening the dialog again, and it lasts until the app closes. Without a keyring the text says so from the start. While the keyring is asked, Done and Finish mark the field and stay. A first start stores a typed key only once it is finished. The key is never in the settings file, a message or a log.
  - A model on this computer: "Address of the model" * / "Adresse des Modells", prefilled with BloodRunner's `http://127.0.0.1:8787/v1`. Only addresses of this computer are taken.
  - Done and Finish mark a field that is needed and empty or wrong, and stay.
- **Theme:** a dialog with a choice card per theme (name and four dots: `bg`, `panel`, `accent`, `text`) and the chips Dark / Light (Dunkel / Hell). It previews at once; Cancel goes back. `about` is English only, so do not show it.
- **Missing folder:** choosing the folder that is missing never creates a label by itself. It asks first, with Cancel as the safe button. Without a desktop portal the field for the path starts empty.
- **Folder:** ask first, because nothing is moved: "The old folder stays as it is. BloodLabel opens the new one." * / "Der alte Ordner bleibt, wie er ist. BloodLabel öffnet den neuen." **Sign out** needs no question, because nothing is lost. **Language** is a menu with "English" and "Deutsch".

## All songs

One list of every song, reached from the side bar and the top bar: "All songs" / "Alle Songs" below Label roster, with the number of songs. The row is the same on the page of a band (#9), which has its own search field below "Songs". Row, filter bar and icons that other apps can use come from BloodTheme (#109).

- **Header:** tag "Songs", title "All your songs." / "Alle deine Songs.", one line with the count, the main button "Add files" / "Dateien hinzufügen" and beside it "Suno link" / "Suno-Link" (see Links to Suno). The line reads "{n} songs, {m} with sound on this computer." / "{n} Songs, {m} davon mit Ton auf diesem Computer.", with filters on "{n} of {m} songs" / "{n} von {m} Songs" and the button "Clear filters" / "Filter zurücksetzen".
- **Filters:** a search field "Search title or band" / "Titel oder Band suchen" (230 wide), then menus "Source" / "Herkunft", "Format", "Band" and "Status", each with "All" / "Alle" first, and the chips "Sound missing" / "Ton fehlt" and "Liked only" / "Nur gelikte". A menu that filters is drawn like a chip that is on and shows the chosen value. All of them work together with the search.
- **Columns:** button 42, title and "{band} · {status}", source 128 (icon and name), format tag 56, length 64, size 68, link 42, gaps `m`; a column is wider if its text needs it. Length and size are in `code`, right-aligned. Rows are 56 high with `line` between them; the playing one is `raised`. Only the list scrolls; the names of the columns stay above it. Page Up and Page Down move the keyboard by the rows in view.
- **A row narrower than 860:** the source is its icon only (its name is still read out), and the size is left out.
- **Source icons:** our own drawings, not logos: a four-point spark for Suno, a grid of steps for FL Studio, a sheet with a note for an own file. They differ by shape, never by colour alone, and each has an accessible name.

The button at the start of a row says what can be done with the sound:

| Sound | Button | Second line |
|---|---|---|
| there | play or pause (`accent` while it is the current song). No download icon | band and status |
| missing, from Suno | link icon, which plays it at Suno, in the browser. The download icon stands in the column of the format | band and status |
| loading | progress ring with a square: a press stops the download ("Stop the download" / "Download abbrechen") | Preparing the download / Download wird vorbereitet, and once there is a percent: Downloading, {p} % / Wird heruntergeladen, {p} % |
| download failed | retry icon, edge `bad`, which opens the choice again | Download failed. Check your internet. / Download misslungen. Prüf dein Internet. (in `bad`; another reason gets its own sentence) |
| missing, not from Suno | a dash, not a button | {band} · No sound file / {band} · Tondatei fehlt |

- **Format and size** show only when the sound is there. While it is not, a Suno song has the download button in the place of its format. An unknown length or size is a dash. A size below ten megabytes has one decimal place: "9.6 MB", in German "9,6 MB".
- **Tooltips:** the button at the start of a row says what it does and the whole title ("Play: {title}"), which the row may have cut. The button of a song that is only at Suno says "Play at Suno" / "Bei Suno abspielen", and the link "Open at Suno" / "Bei Suno öffnen".
- **WAV or MP3:** the download icon in the column of the format opens a menu under it, "Download WAV" / "WAV herunterladen" and "Download MP3" / "MP3 herunterladen". Once a Suno song has its sound, the format in the row is a button with a small arrow down ("Choose the format" / "Format wählen"). Its menu has both formats, with a check at the one in use; the one that is not there yet is offered as "Download {f}".
  - Choosing a format that is there switches to it at once. Suno is not asked.
  - While the other format comes, the sound that is there stays usable, and the second line says "Preparing {f}" / "{f} wird vorbereitet", then "Downloading {f}, {p} %" / "{f} wird heruntergeladen, {p} %". If it does not come, the second line says why, in `warn`, and the format can be chosen again. While it comes, its line in the menu stops it: "Stop the {f} download" / "{f}-Download abbrechen".
- **Stopping a download** asks Suno no further, spends nothing and keeps no file; the downloads of other songs go on. If a yes to a credit had gone out, a message says that the credit may already be spent, and the next download says so too where Suno asks again. A press right after the download was asked for does not count.
  - Both files stay beside the song, and the chosen one is the song's sound, also after a restart. A song that plays stays the current one when its format changes, and the new format is used from the next start.
  - A song that is not from Suno has no download. If its folder has both files, the menu switches between them.
- **Link:** only songs from Suno have it, "Open at Suno" / "Bei Suno öffnen". It opens the browser and never downloads.
- **A download that costs a credit** asks first, in a dialog for questions: "Download for 1 credit?" / "Download für 1 Credit?", "Downloading “{title}” costs 1 of your {n} download credits." / "«{title}» herunterzuladen kostet 1 deiner {n} Download-Credits.", "As" / "Als" with the chips WAV and MP3 (the one that was chosen in the menu), [Cancel] [Download]. A song that has one of the two already is asked about without the chips, because only the other one can come; the question then names it, "As MP3" / "Als MP3". A free download starts at once, in the chosen format. If the answer to an earlier yes got lost, the question also says that the first credit may already be spent (`docs/suno.md`).
  - With one credit left it says "costs your last download credit", and if Suno does not say how many are left, "costs 1 download credit". With none left there is no question.
  - The keyboard starts on Cancel. A yes in the first moment (400 ms) does not count, so that a double click cannot spend a credit.
  - While another dialog or a menu is open, the question waits.
  - A yes counts for the version of the song that was asked about. If another version stands for the song by then, the app asks again. After a yes, the other questions that wait are asked again too, so that their number of credits is right.
  - That a yes may have cost a credit is noted beside the song before it is sent. It is still said after a restart. The next try asks for the format that is chosen then.
  - The dialog is named after all it says, so a screen reader reads the cost and the warning.
- **A file that came but cannot be saved** is kept beside the song and saved at the next try, without asking Suno again. The same goes for a file whose version is in the trash by then.
- **Other reasons for a failed download** have their own line: not signed in, no credit left, not in the plan, Suno busy, the song is not at Suno, the file cannot be saved, and "Try again" for the rest.
- **A sound that was deleted by hand** is noticed when All songs is opened, at the next start, or when playing it fails. Then the row offers the download again.
- **Keyboard:** the list has the Tab stops of the row that has the keyboard: its button, the keeping of a version or the heart of a song ("Like" / "Liken"), its comments (below), the fold (below), its format (if that is a button), its link and its bin. Up and Down stay in the same column, past rows that have nothing there. The menu of formats starts on the format in use, Up and Down move in it, and Escape closes it. When the row with the keyboard leaves the list, for example with "Sound missing" on and its download done, the keyboard goes to that switch and not to the next song.

### Versions of a song

A song can have several versions, for example the two that Suno makes from one prompt. They share the title; they are told apart by their letter, the colour of their mark and the second line, never by the title. Every version has its own id and its own files (`docs/library.md`). The rows are BloodTheme's.

- **Fold:** a song with versions has a button with their number, which opens and shuts them: "Show versions" / "Versionen zeigen", "Hide versions" / "Versionen ausblenden". Which songs are open is not saved. A song that lost its last version, or never had one and has no sound, shows it with 0, to add one. The count of songs does not count versions.
- **Row of a version:** indented under its song, with the letter A, B, C … (after Z: AA, AB …) in one of four colours, in the order the versions were made. The second line is "{source} · {day}", the day as `2027-01-01`, in German `01.01.2027`. Length, size, link, play, download and the bin work as in the row of a song, for this version alone. Its format shows as a tag; for its other format, keep it and choose in the row of the song.
- **Play in the row of the song** plays the version that stands for the song. While another version of it is in the player, that button pauses and goes on with that one.
- **Compare:** playing another version of the song that is in the player starts it at the same place.
- **Keep:** one version can be kept, "Keep this version" / "Diese Version behalten". Its sound is then the sound of the song; pressing it again takes that back, and the newest version stands for the song again. A download never changes which version is kept, and keeping one keeps its format.
- **Bin:** the bin of a version moves only this version to the trash, with Undo. A kept version that comes back by Undo is kept again, unless another one was kept meanwhile. Each deleted version has its own Undo. The trash has a section "Versions" / "Versionen": each row says the song, and its band, source, day, length and size, which tell two versions apart. Deleting one for good removes only its sound.
- **In the menu of the song:** "Add a version" / "Version hinzufügen" and "Suno link" / "Suno-Link" (see Links to Suno). "Add a version" opens the file dialog. Each file becomes a version of this song, at most 100 at a time. A file that a song of the label holds already as its own file is named with the reason. One message names up to three refused files and counts the others.
- **One download at a time** for each song: pressing download on another of its rows says to wait.
- **Keyboard:** the fold and the button that keeps a version are Tab stops of their row, between its button and its format. The three dots are the last stop of the row of a song. They open its menu (add a version or a link, references, featured artists, cover, details, move to band, delete). Each row of a song has a box (on a phone only once "Select" in the menu of a song has ticked the first one); while songs are ticked, a line above the list says how many, with "Move to band", "Delete" and "Cancel". "Move to band" turns the menu into the list of the other bands; a song that is being downloaded, ordered or waiting for "Undo" stays where it is; Up and Down go through it, Escape shuts it. The row of a version keeps its bin.

### Comments at moments

A moment of a song can be marked with a comment. A comment belongs to one version, because two versions of a song are two recordings.

- **Bubble:** the row of a song and of a version has a speech bubble, "Comments" / "Kommentare", with the number of comments once there are some. It is there for every song that has a version, also while its sound is missing. The bubble in the row of a song is about the version that is in the player, else the kept one, else the newest.
- **Dialog** (700 wide) "Comments" / "Kommentare", with the song and the letter of the version: the comments in the order of their moments, each with its time, its text (at most two lines), "Edit" / "Ändern" and a bin. Below them the fields "Time" / "Zeit" and "Comment" / "Kommentar", then [Close] [Add] / [Schliessen] [Hinzufügen]. Only this list scrolls.
- **Time:** filled in with the moment that is playing, else 0:00, and can be typed as `83`, `1:23` or `1:02:03`. Anything else gets the line "Write the time like 1:23." / "Schreib die Zeit wie 1:23.".
- **Play:** the time of a comment is a button, "Play from {t}" / "Ab {t} abspielen". It starts the version there, or jumps there if it is in the player. Without sound nothing happens.
- **Edit** puts a comment back into the two fields, and [Add] becomes [Save] / [Speichern]. The bin removes it at once.
- **Enter** in a field adds or saves. Escape and [Close] leave the dialog.

### Comments in the player

The same comments stand on the line of the player, where they can be written, loved, moved and removed while the song plays. A comment and its heart are one mark with one card.

- **Pop-up:** the mascot says the comment in his speech bubble and the hearts leap up from him. Without him, when the song comes to a comment, its card comes up word by word above its sign. If the place is loved, hearts leap up from it, and while a loved part plays on, single hearts follow. The menu of the eye chooses it under "Comment display" / "Kommentaranzeige": "Animated" / "Animiert" (at first), "Subtle" / "Dezent" (a fade, no hearts) or "Off" / "Aus", side by side. Below it stands whether comments and hearts show at all. "Less motion" leaves the card and no flying hearts.
- **View:** the same menu has "View" / "Ansicht" with "Own lane" / "Eigene Spur" (at first) and "Waveform" / "Wellenform", where the loudness of the song takes the place of the progress bar and the marks stand above it. The waveform is flat until the song is loaded.
- **Open:** a press on a sign shows the same card with "Play from here" / "Ab hier abspielen", a pen and a bin, which removes the comment or the heart at once; a second press closes it. Only one card is there at a time.
- **Write:** the pen, the bubble button or C turns the card into a field with save, heart and, for a comment that exists, the bin, which removes at once. The cross, Escape and a press elsewhere close it without saving. Play and pause stay allowed meanwhile.
- **Heart:** a press on the heart button or H loves the place that plays, or the comment there. Holding the button loves the part that plays meanwhile.
- **Mouse:** a sign can be dragged to another place, and Escape lets go of it. Dragging on the empty line marks a part. Dragging on the progress still seeks.
- **No frames:** the buttons, the signs, the card and the menu have no bright edge. What is open, chosen or has the keyboard has a ground instead.
- **Keyboard:** each sign is a Tab stop; Left and Right move it, Enter opens it, Delete removes it. In the menu of the eye, Left and Right choose among options that stand side by side. While a card is open, only the card and the player are stops. C and H work while no field has the keyboard.

### Links to Suno

A song that is made at Suno can be added by its link, without a file. It then plays at Suno until the user downloads it. Suno's embed player is a web page, and the app has no web view, so nothing plays it inside the app.

- **Buttons:** "Suno link" / "Suno-Link" beside "Add files", for a new song, and in the menu of a song, for one more version.
- **Dialog** (700 wide) "Add a Suno link" / "Suno-Link hinzufügen": a field "Link", and for a new song a field "Title" / "Titel" and the menu "Band". [Cancel] [Add] / [Abbrechen] [Hinzufügen]. Enter in a field adds.
- **Accepted** are `suno.com/song/`, `/embed/` and the short `/s/` links, alone or in a shared message, at most 10. Two links pasted at once become two versions of one song.
- **Title:** may stay empty. The app then asks Suno, which needs a sign-in. If Suno does not say it, the dialog asks for one and the keyboard goes to the field.
- **A song of Suno that the label has already** is not added again. The dialog names the song that has it. For a new song nothing is added then; to an existing song the others are.
- **A song that plays a file** keeps it: if no version was kept, the one with that file is kept before the link is added, so that the new version without a file does not take its place.
- **A song of Suno that is in the trash** is not added again. The dialog says so, because the deleted one could not be restored afterwards.
- **While the label is written,** Cancel waits. While Suno is asked, Cancel closes the dialog and the answer adds nothing.

### Reference tracks

Tracks that a song should sound like. They are kept beside the song and are no versions: its state, length and downloads never look at them. Nothing is sent to Suno, which would cost credits.

- **Button:** "References" / "Referenzen" in the menu of a song, with the number once there is one: "References (2)".
- **Dialog** (700 wide) "References": a line with the title of the song, then one row per reference, the one added first on top: [Play] or [Pause] for a file, [Open] / [Öffnen] for a link, the name and below it the address or "Sound file" / "Tondatei", and [Remove] / [Entfernen]. Below, the fields "Link" and "Name (optional)" / "Name (freiwillig)", the buttons [Add link] [Add file] / [Link hinzufügen] [Datei hinzufügen], and [Close] / [Schliessen]. With many references only the list scrolls.
- **Links** must begin with `https://`. Without a name, the host is the name. A link opens in the browser. What was typed stays until the link is in the list.
- **Files** are copied, the original stays. Only what the player can play is taken; the dialog says why a file is not added, and a message does once the dialog is closed. The name is the name of the file. The dialog of the system chooses them; without one, a field takes a path.
- **Removing** asks nothing: the reference goes to the trash of the app, where it is listed under "References" and can be restored or deleted for good, with its song named.
- Desktop only, like "Add files".

### Featured artists

Further artists of a song, shown behind its band as "feat.". The band of the song stays the one it belongs to.

- **Button:** "Featured artists" / "Mitwirkende" in the menu of a song, with the number once there is one.
- **Dialog** (700 wide) with the same name: a line with the title of the song, one row per artist (the name, below it what they do, and [Remove] / [Entfernen]), then "From your label" / "Aus deinem Label" with one button per other band that the song does not name yet. Below, the fields "Name" and "What they do (optional)" / "Aufgabe (freiwillig)" and [Close] [Add] / [Schliessen] [Hinzufügen]. Enter in a field adds. With many artists only the list scrolls.
- **Saved at once:** every change is written into the song, unless the file changed on the disk meanwhile. A name that is there already only gets the new role. At most 20.
- **In the list** the second line reads "Band feat. A, B · …". Renaming or dropping a band of the label leaves the names in the songs as they were typed.
- **Title and style** / **Titel und Stil:** a button in the dialog once there is a further artist. The dialog offers the title with "(feat. …)" and the style of the song: "Mix" joins the main styles of the band and of the featured bands of the label, "Like …" takes that of one of them, and the text can be changed freely. "Apply" writes both into the song; "Create music" starts from that style. A note reminds that real people need their consent and that no well-known artists belong in a style.
- Desktop only, like "Add files".

### Cover

A square picture of a song, its `cover.png`. A first version with an own picture; making one with an AI provider comes with images and video.

- **Button:** "Cover" in the menu of a song.
- **Dialog** (440 wide) "Cover": the line "The picture of “{title}” in the list. Saved at once.", the cover at 160, or "No cover yet" in a frame, and [Close] [Remove cover] [Choose a picture]. The picture is a PNG or JPEG of at most 16 MB, chosen in the system's file dialog. Its middle square is saved, at most 1024 pixels wide. The chosen file is not touched.
- **In the list** the cover fills the button that plays or downloads the song, with its sign on the dimmed picture (BloodTheme `media_row`).
- Desktop only, like "Add files".

### Create music

"Create music", shown as "New song", stands beside "Songs" on the page of a band. It opens two pages, as in the approved screens. The first asks what the song is about, its mood, who sings and who writes the lyrics. The second, "Words and sound", has the title, the lyrics, the style and what to stay away from. Nothing is asked of Suno before "Make 2 versions".

The song folder is made when the first page is left with an idea in it. From then on "Create music", "Back", "Save draft" and closing the window save. A form that was changed is kept while other pages are looked at, and "Cancel" asks before it is thrown away. A draft has a button "Continue" below "Create music". A file that was changed outside the app meanwhile is not written over.

Where the writer is to write the lyrics, "Write the lyrics" stands below their field ("Write again" once there is text). A model on this computer is asked at once. Claude costs money, so the button only says what is sent, and "Yes, ask Claude" sends it. While it writes, the same button reads "Cancel". The answer fills the lyrics, and a title or style that is still empty. What was typed while waiting stays, with the suggestion below it, and Undo brings back what stood there.

Parts in square brackets, such as "[Verse 1]", stand out in the lyrics in `accent` on a light ground of it. A typed "[" opens BloodTheme's `controls.tag_menu` at the caret, with suggestions under the headings Structure, Vocals, Instrumental and Mood. What follows the bracket narrows them to the parts with a word that begins so. The field keeps the keyboard: Up and Down move the mark, Enter or a press takes a part, Escape closes the window until another "[". A part on a line of its own ends that line. The headings are translated; the names stay English, because Suno reads them.

#### Making the songs

"Make 2 versions" stands at the end of "Words and sound"; without Suno the same button reads "Connect Suno" and leads to the settings. It saves the draft, reads the balance and then asks "Make 2 versions?": that this uses Suno credits, how many there are, and that Suno does not tell the price in advance. The keyboard stands on [Cancel]. Only [Make 2 versions] sends an order.

The order is written beside the song before it is sent. While Suno makes the songs, the page of the song says so and can be left; the draft shows in the songs of the band, and "Continue" leads back to the page. The app asks Suno until both versions are done, also after a restart, and adds them to the song. A version that Suno could not make is named with Suno's words. Once they are there, "Load both into the app" downloads the two newest versions one after the other, in the format of the first; a download that costs a credit is asked about for each on its own, and a no or a failure ends it. "Back to band" shows the versions under their song. The page has a card for each of the two newest versions, side by side where there is room, with its length and day and the buttons that play it (once it is loaded), keep it and open it at Suno. Five stars rate it; the rating stays in the version file, and a press on the last given star takes it away. Once a version is kept, "Details" opens the title of the song, who made its lyrics, music and voice (a person, AI or both) and its credits: names with what they did, added with "+ Add a name". The same entry is in the menu of the song in the list.

When the answer to an order is lost, the page says "Suno may have made the songs." "Check again" sends the same order, which Suno charges once; "Forget this try" asks first. A clear no, such as no credits left, removes the order and shows the draft again.

Below "Stay away from", "Voice" picks the member who sings, as on the first page. Where the band has a voice of its own in the Suno account (`voice_id`), the order names it. "More settings" opens "Model", with Suno's default and the models of the account, and "Weirdness" and "Style strength" from 0 to 100 % in quarters. "Auto" leaves both to Suno, which is where they start.

### What a screen reader is told

Told without moving the keyboard: every message at the bottom of the window, the number of songs after the search or a filter changes it (for the search once the typing rests), a download that is done ("“{title}” is downloaded." / "«{title}» ist heruntergeladen.", also shown as a message) and why a download failed. `ui` marks live regions but does not announce them, so these go to the window's own announcement. Other live regions in the app, such as errors in dialogs, are still silent.

`ui` has no screen reader support on Linux, where its bridge is compiled off, and none on Android. There nothing is read out, by any part of the app.

### Adding files

Files come in with "Add files" or by dropping them onto the window (#114). Nothing goes to the internet, and the originals stay as they are.

- **While files are dragged over the window:** the page is darkened, with a dashed edge in `text`, "Drop here" / "Hier ablegen" and "BloodLabel copies the files. The originals stay where they are, and nothing goes to the internet." / "BloodLabel kopiert die Dateien. Die Originale bleiben, wo sie sind, und nichts geht ins Internet."
- **Versions of a song** are added from its menu (see Versions of a song), without this dialog.
- **Dropped files** go the same way as chosen ones. While a dialog is open, nothing is darkened, and a drop says to close the dialog first. On Linux only: `ui` has no dropped files, so our patch adds them on Wayland and X11 (`ui-patch/files/linux/br_drop.h`), and `app/drop.c` hands them to the app.
- **Dialog** (700 wide) "Add songs" / "Songs hinzufügen", "Check the title, the band and what the song was made with." / "Prüf Titel, Band und womit der Song gemacht ist." Per file: a title field (from the file, if it has one), format, length and size below it, menus "Band" and "Made with" / "Gemacht mit" ("Own file" / "Eigene Datei" preselected, or "FL Studio"), and a button that leaves the file out. [Cancel] [Add {n} songs] / [Abbrechen] [{n} Songs hinzufügen].
- **A file that cannot be added** is named in the dialog with the reason, edge `bad`, for example "{file} is not added: the app cannot play this kind of file. Use WAV, MP3, FLAC, AIFF, OGG or Opus." The other reasons: damaged, over 256 MB (MP3: 64 MB), over 20 minutes, not readable, not written, and a sound that a song of the label holds already.
- **No band yet:** a message says to sign one first. **No file dialog** (no portal): a dialog asks for the path of one file.
- A phone has no "Add files" yet.

### Releases

A release puts songs of one band in an order, as a single, EP or album.

- **On the page of a band**, between the line-up and the songs: "Releases" / "Veröffentlichungen", one row for each ("EP · 4 songs · 2027-03-01") and "New album or EP" / "Neues Album oder EP".
- **The form** is a page of its own: the choice Single, EP or Album with a hint on the usual number of songs, which never stops anything, the title, a planned date as free text, and the songs in BloodTheme's `order_list`. A song is taken out with its cross and put in with "+ Add songs": a dialog with a search and a box for each song of the band that is not in yet (`controls.pick_row`), and a button that adds the ticked ones. The order changes by dragging a handle, or with the arrow keys on it. From 860 wide the fields stand left of the songs, and a phone stacks the buttons.
- **Cover:** above the title, a square with the buttons "Choose a picture" / "Bild wählen" and, once there is one, "Remove cover" / "Cover entfernen". The middle square of the picture is used. It is written with "Save", so Cancel leaves the old one.
- **Saving** needs a title. A release that was changed on disk meanwhile is not overwritten.
- **Nothing typed is lost:** the form of a release is kept while other pages are open, and Cancel and closing the window ask before changes are dropped.
- **Delete** moves the release to the trash, with Undo. Its songs stay where they are.

### Deleting and the trash

Nothing is deleted at Suno, and nothing leaves the label folder until the user deletes it for good (`docs/library.md`, Trash). The bin is BloodTheme's, on a song row.

- **Song:** the bin at the end of its row, on All songs and on the page of its band. No question: the song goes to the trash and a message says "“{title}” is in the trash." / "«{title}» liegt im Papierkorb.", with [Undo] / [Rückgängig]. The message stays 10 seconds, and as long as the keyboard is on Undo. A song that plays stops. The keyboard goes to the bin of the next row, else of the one before, else to "Add files".
- **Band:** "Drop band" / "Entlassen" on its page, beside the header. It asks first, with the number of songs, and the keyboard starts on "Keep band". Then the roster shows, with the same message and Undo.
- **Trash:** below the bands in the side bar, above Settings. A narrow window has a bin in the top bar, a phone a card in Settings and an arrow back. Sections "Bands", "Songs", "Versions" and "Releases", newest first. A band says how many songs are inside, a song and a release their band, a version its song. Each row has [Restore] / [Wiederherstellen] and [Delete for good] / [Endgültig löschen]; "Empty trash" / "Papierkorb leeren" is in the header, on a phone below the list.
- **For good:** both ways ask first, say what is removed (for a Suno song, that it stays at Suno) and that it cannot be undone. The keyboard starts on Cancel.
- **Undo and Restore** never bring back something else: if the trash holds a newer folder under the same name, nothing is moved and a message says so.
- **After Restore or Delete for good** the keyboard stays at the same place in the list, else goes to the row before, else back to where the trash is reached from.

### Empty

- **No songs:** dashed area like the empty roster, "No songs yet" / "Noch keine Songs", "Make music in Suno or FL Studio, or drag files from your computer into this window." / "Mach Musik in Suno oder FL Studio, oder zieh Dateien vom Computer in dieses Fenster.", [Add files]. No filter bar.
- **No result:** "No song matches" / "Kein Song passt", "Nothing fits this search and these filters." / "Zu dieser Suche und diesen Filtern gibt es nichts.", [Clear filters].

Status in German: Entwurf, In Arbeit, Fertig, Behalten, Veröffentlicht.

## Frame, empty states and messages

An empty state says what is missing and offers the one next step. The roster shows an area with a dashed edge in `quiet`, 260 high, centred: title `h2`, line, main button. `ui` has no dashed edges: draw them with `v.canvas`, or use a plain edge.

| Where | English | German |
|---|---|---|
| Side bar | Label roster / {n} bands / No bands yet / Bands / + Sign a new band / Settings | Übersicht / {n} Bands / Noch keine Bands / Bands / + Band unter Vertrag nehmen / Einstellungen |
| A band in it | {genre} · {n} members / {genre} · Solo * | {genre} · {n} Mitglieder / {genre} · Solo |
| Roster header | Your bands, all in one place. / Your label has no bands yet. | Deine Bands, alle an einem Ort. / Dein Label hat noch keine Bands. |
| Roster with bands | Sign bands, build out their line-ups, give every artist a voice that stays theirs, then make music with a prompt. / bands, artists, songs / Roster / Open band | Nimm Bands unter Vertrag, stell sie zusammen, gib allen eine eigene Stimme und mach dann Musik aus einer Idee. / Bands, Mitglieder, Songs / Bands / Band öffnen |
| Empty roster | Sign your first band / A name, a genre and a few words are enough. You add the people next. [Sign a new band] | Nimm deine erste Band unter Vertrag / Ein Name, ein Genre und ein paar Worte reichen. Die Leute kommen danach. [Band unter Vertrag nehmen] |
| New band | Sign a new band / The basics. You add the people next. / Band name / Genre (any text, suggestions below) / Main style (New songs of the band start with it.) [Suggest one] / About the band [Cancel] [Sign band] | Band unter Vertrag nehmen / Das Wichtigste zuerst. Die Leute kommen danach. / Name der Band / Genre (frei eingeben, Vorschläge darunter) / Hauptstil (Gilt für jeden neuen Song der Band.) [Vorschlagen lassen] / Über die Band [Abbrechen] [Unter Vertrag nehmen] |
| Edit band | [Edit band] / Edit band / Name, genre and a few words about the band. [Cancel] [Save] | [Band bearbeiten] / Band bearbeiten / Name, Genre und ein paar Worte über die Band. [Abbrechen] [Speichern] |
| Suggest a main style with Claude | Sends name, genre and words to Claude. Costs money, at most two requests. [Cancel] [Yes, ask Claude] | Schickt Name, Genre und Text an Claude. Kostet Geld, höchstens zwei Anfragen. [Abbrechen] [Ja, Claude fragen] |
| Line-up | Line-up / Each artist keeps the same voice on every song. / [Edit] | Besetzung / Jede Person behält auf jedem Song dieselbe Stimme. / [Bearbeiten] |
| Add a member | Add a member / Everyone in the band is invented. Singers also get a voice. / Name / What do they do? / Vocals, Voice / Describe the voice / Story [Cancel] [Add member] | Mitglied hinzufügen / Alle in der Band sind erfunden. Wer singt, bekommt auch eine Stimme. / Name / Was macht die Person? / Gesang, Stimme / Beschreib die Stimme / Geschichte [Abbrechen] [Hinzufügen] |
| Band, no members | Nobody is in the band yet. * [+ Add a member] | Noch ist niemand in der Band. [+ Mitglied hinzufügen] |
| Band, no songs | No songs yet. An idea is enough. * [Create music] / without Suno: Connect Suno to make songs. * [Connect Suno] | Noch keine Songs. Eine Idee reicht. [Musik machen] / Verbinde Suno, um Songs zu machen. [Mit Suno verbinden] |
| Player bar | Press play on any song to start. Nothing plays until you do. | Drück bei einem Song auf Play. Vorher spielt nichts. |
| Folder missing, whole page | Your label folder is missing. It was at {folder}. Is the drive connected? * [Try again] [Change folder] | Dein Label-Ordner fehlt. Er lag in {folder}. Ist das Laufwerk angeschlossen? [Nochmal versuchen] [Ordner ändern] |
| Folder not readable, whole page | Your label folder cannot be read. It is at {folder}. Check that you may open it, then try again. * [Try again] [Change folder] | Dein Label-Ordner lässt sich nicht lesen. Er liegt in {folder}. Prüf, ob du ihn öffnen darfst, und versuch es nochmal. [Nochmal versuchen] [Ordner ändern] |

| Message or question | English * | German |
|---|---|---|
| `ok` | {band} is signed. | {band} ist unter Vertrag. |
| `ok`, Undo | {band} is in the trash. [Undo] | {band} liegt im Papierkorb. [Rückgängig] |
| `Offline` | No connection to Suno. Check your internet and try again. | Keine Verbindung zu Suno. Prüf dein Internet und versuch es nochmal. |
| `SignInTimedOut` | The sign-in took too long. Try again. | Die Anmeldung hat zu lange gedauert. Versuch es nochmal. |
| Keyring `Locked` | Your keyring is locked. Unlock it, then try again. | Dein Schlüsselbund ist gesperrt. Entsperr ihn und versuch es nochmal. |
| Kept in `Memory` | This computer has no keyring that works. You sign in again after each start. | Dieser Computer hat keinen Schlüsselbund, der geht. Du meldest dich nach jedem Start neu an. |
| A sign-out that Suno did not confirm | You are signed out here, but Suno did not confirm it. To be sure, end the access of BloodLabel in your Suno account, too. | Du bist hier abgemeldet, aber Suno hat es nicht bestätigt. Beende zur Sicherheit auch in deinem Suno-Konto den Zugriff von BloodLabel. |
| Damaged songs | {n} songs in your label cannot be read. Their files were left as they are. | {n} Songs in deinem Label lassen sich nicht lesen. Ihre Dateien bleiben, wie sie sind. |
| No speaker | No speaker found. The song goes on when one is back. | Kein Lautsprecher gefunden. Der Song läuft weiter, sobald einer da ist. |
| Changed elsewhere | This file was changed outside BloodLabel. Nothing was saved. [Load again] | Diese Datei wurde von einem anderen Programm geändert. Nichts wurde gespeichert. [Neu laden] |
| Question | Drop {band}? The band and its {n} songs move to the trash in your label folder. [Keep band] [Drop band] | {band} entlassen? Die Band und ihre {n} Songs kommen in den Papierkorb in deinem Label-Ordner. [Behalten] [Entlassen] |
| Question, missing folder chosen | Create an empty label here? Your label was in this folder, and the folder is missing. If it is on a drive, cancel and connect the drive first. [Cancel] [Create label] | Hier ein leeres Label anlegen? In diesem Ordner lag dein Label, und der Ordner fehlt. Liegt er auf einem Laufwerk, brich ab und verbinde es zuerst. [Abbrechen] [Label anlegen] |
| Question | Discard what you wrote? [Keep writing] [Discard] | Geschriebenes verwerfen? [Weiterschreiben] [Verwerfen] |

## Differences from the approved pictures

| Pictures | This page | Why |
|---|---|---|
| Corners: buttons and fields 6, chips 18 or fully round | 10 | `corners.medium` is for controls and cards |
| Weight 600; in Canva also bold second lines | 600 and 400 | the package has no other weights |
| Selected or hovered in the side bar: a mixed grey, no edge | `raised`, selected with an edge in `side_text` | BloodTheme's rule. In light mode the mix has only 4.42:1 |
| Edge in `accent` or none on selected chips and cards, in `quiet` on the progress | `accent_text`, on the bars `side_text` | BloodTheme's rule |
| Empty tracks and switches: a mixed grey | `panel` with an edge | the package has no such colour |
| Badges in `accent`, `ok`, `warn` | the band's own colour | status colours are not decoration |
| Times in the text font, wide-spaced small headings | `code`; normal spacing | digits must line up; `ui` spaces letters only on Android |
| No line beside the side bar; only 1280 wide | `line`; a narrow layout | both sides are white in light mode; the window works from 1000 × 700 |

## Not tried yet

Everything that is built was drawn with Blood 0.0.26 and the real fonts, in all seven themes, dark and light, in both languages, at 1000 × 700, 1100 × 700 and 1280 × 800: no button wraps or is cut. The real app ran on a hidden X11 desktop. Not tried: a screen reader, a real desktop portal, Windows and macOS, and a person who uses the app.

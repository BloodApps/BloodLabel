# Security

## Report a problem

Please do not open a public issue, discussion or pull request for a security problem.

Use the private form instead: [Report a vulnerability](https://github.com/BloodApps/BloodLabel/security/advisories/new). Only you and the maintainer can see it.

Please include:

- the version or commit, and your system
- what an attacker can do, and what they need for it
- the steps or a small example that shows it

Never include your keys, tokens, account data or songs.

There is no guaranteed response time. Please give us time to publish a fix before you write about the problem. If you like, the advisory will name you.

## Supported versions

Only the current `main` is supported. There is no release yet.

## What the app protects

The sign-in to Suno and the key for Claude lie in the keyring of your system, or only in memory until the app closes if there is no usable keyring. [docs/suno.md](docs/suno.md) says what is not protected, and [docs/writer.md](docs/writer.md) how the key is used.

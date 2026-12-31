# Contributing

- Open an issue first.
- Branch: `issue-<number>-<short-name>`.
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/).
- One change per pull request.
- A visible change gets a line in [CHANGELOG.md](CHANGELOG.md).
- Run `./check.sh` before a pull request. CI runs the same script.
- Run `sh .githooks/install.sh` once per clone. It stops pushes with private data, see [.githooks/README.md](.githooks/README.md).
- Pull requests are merged by squash, so their title follows Conventional Commits, too.
- Never add keys, tokens, account data, e-mail addresses, paths from your home folder or real artists or songs, also not in tests. Use invented examples.
- A new package goes into `members` in `workspace.blood` and states its own `caps`, see [docs/architecture.md](docs/architecture.md).

Report security problems privately, see [SECURITY.md](SECURITY.md). The [Code of Conduct](https://github.com/BloodApps/BloodRunner/blob/main/CODE_OF_CONDUCT.md) applies.

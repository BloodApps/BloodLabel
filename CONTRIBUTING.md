# Contributing

- Open an issue first.
- Branch: `issue-<number>-<short-name>`.
- Commits follow [Conventional Commits](https://www.conventionalcommits.org/).
- One change per pull request.
- A visible change gets a line in [CHANGELOG.md](CHANGELOG.md).
- Run `./check.sh` before a pull request. There is no CI yet.
- Never add keys, tokens, account data, e-mail addresses, paths from your home folder or real artists or songs, also not in tests. Use invented examples.
- A new package goes into `members` in `workspace.blood` and states its own `caps`, see [docs/architecture.md](docs/architecture.md).

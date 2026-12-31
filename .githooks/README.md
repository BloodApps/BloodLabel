# Hooks

They stop a push that contains private data, and check that commit messages follow Conventional Commits. Install them once per clone, from the top folder:

```sh
sh .githooks/install.sh
```

Then write your own private words into the list that the installer names. It stays on your computer.

GitHub Actions runs the same check again for every pull request and for `main`. That is after the push, so it cannot keep anything private. The [guidelines](https://github.com/BloodApps/BloodApps.github.io/blob/main/GUIDELINES.md#private-data) say what the check cannot find.

The files are copies. The originals and their tests are in [BloodApps.github.io](https://github.com/BloodApps/BloodApps.github.io/tree/main/.githooks).

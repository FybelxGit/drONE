# Code signing policy

Windows releases of drONE (installer, VST3 plug-ins and standalone apps) are signed.

**Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by [SignPath Foundation](https://signpath.org).**

## How releases are built and signed

- Every release is built from the tagged source in this repository by the GitHub Actions workflow
  [`.github/workflows/build.yml`](.github/workflows/build.yml). No binaries are built or signed on personal machines.
- The workflow sends the unsigned build to SignPath. Each signing request must be approved manually by an approver (see below).
- Only files built from this repository are signed. Third-party components are compiled from source as part of the build
  (see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- Product name and version in the file metadata are set by the build (`drONE`, project version from `CMakeLists.txt`).

## Team roles

| Role | Members |
|---|---|
| Committers and reviewers | [Fynn Becker (@FybelxGit)](https://github.com/FybelxGit) |
| Approvers | [Fynn Becker (@FybelxGit)](https://github.com/FybelxGit) |

Changes from people outside the team are only merged after review by a reviewer.
All team members use multi-factor authentication for GitHub and SignPath.

## Privacy policy

This program will not transfer any information to other networked systems unless specifically requested by the user
or the person installing or operating it.

drONE has no online features: no update checks, no analytics, no accounts. Presets and settings are stored only on
the local computer (`Documents/drONE`).

## Uninstalling

- Windows: *Settings → Apps → drONE → Uninstall* (or the "drONE deinstallieren" entry in the Start menu).
  This removes the plug-ins from `C:\Program Files\Common Files\VST3`, the standalone apps and the manual.
  Your own presets in `Documents\drONE` are kept.
- macOS: delete `drONE*.vst3` from `~/Library/Audio/Plug-Ins/VST3` and `drONE*.component` from `~/Library/Audio/Plug-Ins/Components`.
- Linux: delete `drONE*.vst3` from `~/.vst3`.

## Reporting a problem

If you think a signed drONE binary behaves maliciously or was not built from this repository, please open an issue
in this repository.

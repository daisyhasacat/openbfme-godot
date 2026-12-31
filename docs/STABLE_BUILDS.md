# Stable Mac and Windows builds

One command on an Apple Silicon Mac builds, tests and packs both games from the checked-out commit:

```sh
tools/release/build_stable.sh
```

The zips and their checksums land in `workspace/stable/<version>/`:

- `openbfme-<version>-macos-arm64.zip`: the game and the launcher, macOS 13 or later
- `openbfme-<version>-windows-x64.zip`: the game alone, Windows 10/11 x64

Neither holds game files. `--platforms mac` or `--platforms windows` builds one of them. The script's header lists what it needs.

What is checked: the unit tests on the Mac build (the five MP3 decode cases only with reference fixtures in
`workspace/audio_fixtures`; the script says when they did not run), each zip's file list and contents, the build record inside each library, that the Windows
zip can be rebuilt byte for byte, and that the packaged Mac game starts. The packages are ad-hoc signed (Mac) or unsigned (Windows).

The Windows game cannot start on a Mac. The **Windows game package** workflow builds the same commit on GitHub and starts it on Windows for
every push. GitHub's macOS runners are often not available to a fork (the jobs end as *cancelled* after 15 minutes without a step), so the
Mac package is built with this script and does not depend on them.

For a private Windows installer that includes your own game files, see [WINDOWS_FROM_MAC.md](WINDOWS_FROM_MAC.md). Never share or upload it.

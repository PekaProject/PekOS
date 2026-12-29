# PekOS releases

English · [Русский](ru/RELEASES.md)

To update an installation, open [About](OS.md#updating-an-existing-installation) or boot the floppy from [PekOS.zip](https://pekaproject.github.io/PekOS/pekos/PekOS.zip). Restart the virtual computer afterwards. Applications and [Dev](https://pekaproject.github.io/PekOS/dev/PekaDev.zip) have their [own updates](APPS.md).

The archive contains [boot instructions](../system/README.md) for both disk images.

## Checking a build

The version numbers are in [version.h](../system/os/version.h) and [package.app](../system/dev/package.app). Commit the sources after changing a version. Run either command from the repository root to check the archive for the current commit.

```sh
task release:build -- pekos
task release:build -- dev
```

Dev needs LuaJIT 2.1. Release builds use the D2 and Peka Computer revisions in [peka.lock](../peka.lock) and ignore adjacent checkouts.

## Publishing

The owner runs the [updates workflow](https://github.com/PekaProject/PekOS/actions/workflows/updates.yml) on `main`. Choose `pekos`, `dev` or `both`. For an application, select `app` and specify the channel. The `pages-packages` branch holds the packages. Use `sources` to update the [source list](../distribution/sources.json).

Before signing, check the commit hash, versions, contents of the `packages` artifact and catalog URLs. The `pekos-signing` environment signs only manifests. The workflow verifies the signatures, records them in [versions.json](../distribution/versions.json) and deploys to GitHub Pages.

Use `check` to verify without publishing. If deployment failed after the signatures were saved, run `publish`. Rebuild the site locally with `task release:site` using a full checkout of `main` and `pages-packages`.

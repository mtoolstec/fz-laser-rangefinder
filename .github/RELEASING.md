# Releasing Laser Rangefinder

[CI](workflows/build.yml) tests pull requests and pushes to `main` and archives the FAP in the Actions run. Only a push to `mtoolstec/fz-laser-rangefinder` with a final commit subject matching `release: major.minor` starts Catalog submission. Tags alone have no effect.

## Before the first release

1. Keep the [source repository](https://github.com/mtoolstec/fz-laser-rangefinder) public and maintain the [Catalog fork](https://github.com/mtoolstec/flipper-application-catalog). The submitting account must be able to push a branch to that fork and open a PR against `flipperdevices/flipper-application-catalog`.
2. In the [source repository's Actions secrets](https://github.com/mtoolstec/fz-laser-rangefinder/settings/secrets/actions), set `FLIPPER_CATALOG_TOKEN`. A classic GitHub PAT with `public_repo` from the fork owner can cover both public repositories. Use a short expiry and rotate it. The source repository's default `GITHUB_TOKEN` cannot push to the fork. Keep the token out of commits, logs and PRs.
3. Capture the app with qFlipper. Save at least one **unmodified landscape** PNG in `firmware/screenshots/`, starting with `01.png`. The first is the preview. Use the original orientation, dimensions and format. Keep the portrait README images separate.

## Each release

1. Test the hardware and review the [Catalog requirements](https://github.com/flipperdevices/flipper-application-catalog/blob/main/documentation/Contributing.md). Check the wiring, laser start/stop, measurement controls and sensor detection. Review artwork licenses and the [PR template](catalog-pr.md), including the AI disclosure.
2. Set `fap_version` in [application.fam](../firmware/application.fam) to a higher `major.minor` than the published version. Add the matching `v1.0:` style section to the [changelog](../firmware/CHANGELOG.md). Update the [Catalog description](../firmware/README.md) and screenshots as needed.
3. Run `SANITIZE=1 bash tests/run.sh` and `(cd firmware && ufbt)` from the repository root. Review `git status --short` and include new paths and removed paths in the same commit. For version 1.0, the final commit subject on `main` must be exactly `release: 1.0`. If using squash merge, set that subject on the squash commit.
4. After a successful build, the workflow generates `applications/GPIO/flipper_lrf/manifest.yml` from the exact pushed SHA with `subdir: firmware`. It validates the public source with the official `tools/bundle.py --nolint`, pushes only the manifest to the fork and opens a draft PR. The first release creates the entry. Later releases check the upstream version before updating it.
5. Open the draft from the Actions log, confirm the AI disclosure and complete the author checklist yourself. Select **Ready for review**. Catalog maintainers decide acceptance. A successful workflow alone does not publish the app.

Rerunning the same push reuses an identical release branch and an open PR. A divergent branch stops the job for review. If a release failed before pushing the branch, fix the inputs and use the same release subject on the corrected commit. For a changed submission after a branch was pushed, review the open PR before choosing another version. No branch is force-pushed.

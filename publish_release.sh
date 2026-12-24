#!/usr/bin/env bash
#
# Publish the CapSim v0.1.0-beta GitHub release.
#
# Run this from a terminal that is authenticated to GitHub (either `gh auth login`
# has been done, or GITHUB_TOKEN is exported with `repo` scope). The build shell
# could not authenticate, so the push + release creation is handed off here.
#
# It (1) pushes the commit and the tag, then (2) creates the release and attaches
# the four binaries. If `gh` is not available/authenticated, it prints the manual
# web-UI steps instead (the tag will already be pushed).
set -euo pipefail
cd "$(dirname "$0")"

TAG="v0.1.0-beta"
TITLE="CapSim v0.1.0 (beta)"
REPO_URL="https://github.com/C0m3b4ck/CapSim"
ASSETS=(build/capsim build/CapSim-x64.exe build/CapSim-x64-legacy.exe build/CapSim-x86.exe)

# Sanity: every release asset must exist.
for f in "${ASSETS[@]}"; do
  [[ -f "$f" ]] || { echo "ERROR: missing release asset '$f' — run the build scripts first." >&2; exit 1; }
done

# 1. Push the commit and the tag so the release has something to point at.
echo ">> Pushing main and tag $TAG to origin ..."
git push origin main --tags

# 2. Create the release.
if command -v gh >/dev/null 2>&1 && gh auth status >/dev/null 2>&1; then
  echo ">> Creating GitHub release via gh ..."
  gh release create "$TAG" "${ASSETS[@]}" \
    --title "$TITLE" \
    --notes-file RELEASE_NOTES.md
  echo ">> Done: $REPO_URL/releases/tag/$TAG"
else
  cat >&2 <<EOF
>> gh is not available or not authenticated here, so the release was NOT created.
>> The tag $TAG has been pushed. Create the release manually:
     1. Open $REPO_URL/releases/new?tag=$TAG
     2. Title:            $TITLE
     3. Description:      paste the contents of RELEASE_NOTES.md
     4. Attach binaries:  ${ASSETS[*]}
   Or run \`gh auth login\` (or set GITHUB_TOKEN) and re-run this script.
EOF
  exit 1
fi
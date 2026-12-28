#!/usr/bin/env bash
# Publish the packages in a folder as a GitHub release (docs/packaging.md#releases). Run by
# .github/workflows/release.yml after every test and package job has passed.
#
#   tools/publish-release.sh DIST
#
# Needs gh with GH_TOKEN and GH_REPO, and GitHub's GITHUB_REF, GITHUB_REF_NAME and GITHUB_SHA.
# A tag vX.Y.Z makes the release of that name. A branch makes the automatic release build-<hash>,
# marks it Latest, then deletes the older automatic releases; version releases are never deleted.
set -euo pipefail
dist="$1"

if [[ "$GITHUB_REF" == refs/tags/v* ]]; then
    gh release create "$GITHUB_REF_NAME" "$dist"/* --title "Pitagoras $GITHUB_REF_NAME" \
        --generate-notes --verify-tag --latest
    exit
fi

# A rerun of an old run must not replace a newer build.
head="$(gh api "repos/$GH_REPO/commits/$GITHUB_REF_NAME" --jq .sha)"
if [[ "$head" != "$GITHUB_SHA" ]]; then
    echo "$GITHUB_REF_NAME is at ${head::7} now; not publishing ${GITHUB_SHA::7}."
    exit
fi

# Not the bare hash: git cannot tell a tag of that name from the commit.
tag="build-${GITHUB_SHA::7}"
if gh release view "$tag" >/dev/null 2>&1; then  # a rerun for the same commit
    gh release upload "$tag" "$dist"/* --clobber
    gh release edit "$tag" --draft=false --latest
else
    # gh uploads to a draft and publishes it last, so the older release stays until this one is whole.
    gh release create "$tag" "$dist"/* --target "$GITHUB_SHA" --latest \
        --title "Pitagoras ${GITHUB_SHA::7} ($(date -u +%Y-%m-%d))" --notes \
        "Automatic build of commit $GITHUB_SHA ($GITHUB_REF_NAME), published after all tests passed. The next one replaces it. See the README for how to start each package."
fi

# "continuous" is what the automatic release was called before.
gh release list --limit 100 --json tagName --jq '.[].tagName' | while read -r old; do
    if [[ "$old" != "$tag" && ( "$old" =~ ^build-[0-9a-f]{7}$ || "$old" == continuous ) ]]; then
        gh release delete "$old" --cleanup-tag --yes </dev/null || echo "::warning::could not delete $old"
    fi
done

#!/bin/bash
# psremote-update.sh - keep PS Remote Play current with upstream VitaRPS5.
#
# One command:
#   ./tools/psremote-update.sh            fetch upstream, rebase onto its newest release tag, build
#   ./tools/psremote-update.sh --build    build the current main only (no fetch, no rebase)
#   ./tools/psremote-update.sh --push     also push the rebased main to origin (force-with-lease)
#   ./tools/psremote-update.sh --tag TAG  rebase onto TAG instead of the newest release
#
# Output: dist/PSRemotePlay-<upstream version>-psremote-<short sha>.vpk and, next to it,
# the unpacked eboot.bin for an FTP update of an installed copy (ux0:app/KARL00006/eboot.bin).
#
# The fork keeps its changes as plain commits on top of an upstream release tag. A rebase
# replays them onto the newer tag. If one no longer applies, the script stops, aborts the
# rebase (main is left exactly as it was) and names the commit that needs a hand fix.
#
# Needs: git, Docker (the build runs in upstream's vitaki-fork-dev image, built on first use
# from the repo's Dockerfile), unzip.

set -euo pipefail

UPSTREAM_URL="https://github.com/mauricio-gg/vitaki-vitarps5.git"
BRANCH="main"
RELEASE_TAG_RE='^v[0-9]+\.[0-9]+\.[0-9]+$'

die() { echo "psremote-update: $*" >&2; exit 1; }
say() { echo "==> $*"; }

do_fetch=1
do_push=0
want_tag=""
while [ $# -gt 0 ]; do
  case "$1" in
    --build) do_fetch=0 ;;
    --push) do_push=1 ;;
    --tag) want_tag="${2:?--tag needs a tag}"; shift ;;
    -h|--help) sed -n '2,19p' "$0"; exit 0 ;;
    *) die "unknown option $1 (try --help)" ;;
  esac
  shift
done

cd "$(git rev-parse --show-toplevel)"
[ "$(git rev-parse --abbrev-ref HEAD)" = "$BRANCH" ] || die "check out $BRANCH first"
git diff --quiet --ignore-submodules && git diff --cached --quiet --ignore-submodules || die "uncommitted changes; commit or stash them first"
git remote get-url upstream >/dev/null 2>&1 || git remote add upstream "$UPSTREAM_URL"

# The upstream release this branch currently sits on: the newest plain vX.Y.Z tag reachable
# from HEAD (our own tags look like v4.2.2-psremote.1 and are skipped by the pattern).
current_base() {
  git tag --merged HEAD --sort=-v:refname | grep -E "$RELEASE_TAG_RE" | head -1
}

if [ "$do_fetch" = 1 ]; then
  say "Fetching upstream tags"
  git fetch --quiet upstream --tags
  base="$(current_base)"
  [ -n "$base" ] || die "no upstream release tag found under $BRANCH"
  if [ -n "$want_tag" ]; then
    target="$want_tag"
  else
    target="$(git tag -l --sort=-v:refname | grep -E "$RELEASE_TAG_RE" | head -1)"
  fi
  git rev-parse -q --verify "refs/tags/$target" >/dev/null || die "tag $target not found"
  say "Base now: $base   newest upstream release: $target"

  if [ "$base" != "$target" ]; then
    backup="backup/$BRANCH-on-$base-$(date +%Y%m%d-%H%M%S)"
    git branch "$backup"
    say "Rebasing our $(git rev-list --count "$base"..HEAD) commits onto $target (old main kept as $backup)"
    if ! git rebase --onto "$target" "$base" "$BRANCH"; then
      stuck="$(git log -1 --format='%h %s' REBASE_HEAD 2>/dev/null || echo '?')"
      git rebase --abort || true
      die "commit '$stuck' no longer applies on $target. main is unchanged. Fix it by hand:
  git rebase --onto $target $base $BRANCH   # resolve, git add, git rebase --continue"
    fi
  else
    say "Already on the newest upstream release"
  fi
fi

base="$(current_base)"
version="${base#v}"
sha="$(git rev-parse --short HEAD)"

say "Submodules the Vita build needs"
git submodule update --init --depth 1 \
  third-party/nanopb third-party/jerasure third-party/gf-complete \
  third-party/curl vita/third_party/tomlc99

say "Building $version +$(git rev-list --count "$base"..HEAD) local commits ($sha) in Docker"
# tools/build.sh rewrites vita/include/version.h; put it back afterwards so the tree stays clean.
trap 'git checkout -- vita/include/version.h 2>/dev/null || true' EXIT
VITARPS5_RELEASE_VERSION="$version" ./tools/build.sh --env prod

vpk="build/vitarps5.vpk"
[ -f "$vpk" ] || die "build finished but $vpk is missing"
mkdir -p dist
out="dist/PSRemotePlay-$version-psremote-$sha.vpk"
cp "$vpk" "$out"
rm -f "VitaRPS5v$version.vpk"   # build.sh's extra copy in the repo root
unzip -p "$out" eboot.bin > "dist/eboot-$version-psremote-$sha.bin"
unzip -p "$out" sce_sys/param.sfo | strings | grep -qx "PS Remote Play" || die "param.sfo title is not 'PS Remote Play'"
unzip -p "$out" sce_sys/param.sfo | strings | grep -qx "KARL00006" || die "param.sfo title id is not KARL00006"

say "Done"
ls -l "$out" "dist/eboot-$version-psremote-$sha.bin"
shasum -a 256 "$out" "dist/eboot-$version-psremote-$sha.bin"

if [ "$do_push" = 1 ]; then
  say "Pushing $BRANCH to origin"
  git push --force-with-lease origin "$BRANCH"
fi

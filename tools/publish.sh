#!/bin/bash
# Publishes main to the public repository on GitHub, and a release with
# the downloads tools/release.sh made:
#
#   tools/publish.sh --dry             build and check the public copy only
#   tools/publish.sh                   push main
#   tools/publish.sh <version>         push main, then release <version>
#                                      (re/release/<version>/ as release.sh
#                                      left it; the tag is v<version>)
#
# Needs `gh auth login`. The repository is <account>/YR-OS (YROS_REPO for
# another name); it is made, public, the first time.
#
# The public history is this one rewritten by tools/publish_filter.py:
# every author and committer address becomes the account's GitHub no-reply
# address, and the words in re/publish-words.tsv (never committed) are
# replaced in every text file and message. The rewrite comes out the same
# every time, so a publish only adds commits: a plain push, never forced.
# Before anything is pushed the copy is checked: no other address, none of
# the words left anywhere in its history, the same files as main.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
cd "$here"
dry=
version=
case "${1:-}" in
--dry) dry=1 ;;
"") ;;
*) version=$1 ;;
esac
words=$here/re/publish-words.tsv
[ -f "$words" ] || { echo "no $words"; exit 2; }
if [ -n "$dry" ]; then
	account=${YROS_ACCOUNT:-example}
	address="0+$account@users.noreply.github.com"
else
	account=$(gh api user -q .login)
	address="$(gh api user -q .id)+$account@users.noreply.github.com"
fi
repo=$account/${YROS_REPO:-YR-OS}
work=$here/re/publish
mirror=$work/mirror.git
mkdir -p "$work"
rm -rf "$mirror"
git init -q --bare "$mirror"

# The copy.
git rev-list --objects refs/heads/main >"$work/paths.txt"
git fast-export --show-original-ids --reencode=yes --signed-tags=strip refs/heads/main \
	| python3 tools/publish_filter.py "$address" "$words" "$work/paths.txt" \
	| git --git-dir="$mirror" fast-import --quiet
local_tip=$(git rev-parse refs/heads/main)
public_tip=$(git --git-dir="$mirror" rev-parse refs/heads/main)
echo "main $local_tip is published as $public_tip ($(git --git-dir="$mirror" rev-list --count main) commits)"

# The checks.
bad=0
others=$(git --git-dir="$mirror" log --format='%ae%n%ce' main | sort -u | grep -vxF "$address" || true)
if [ -n "$others" ]; then echo "other addresses in the copy: $others"; bad=1; fi
private=$(git config user.email || true)
if [ -n "$private" ] && git --git-dir="$mirror" log --all --format='%B' | grep -qiF "$private"; then
	echo "the private address is in a message"; bad=1
fi
if [ -n "$private" ] && [ -n "$(git --git-dir="$mirror" log -S"$private" --format=%h main)" ]; then
	echo "the private address is in a file"; bad=1
fi
while IFS=$'\t' read -r pattern expression _; do
	case "$pattern" in '#'* | '') continue ;; esac
	# Any version of any file, and the messages.
	if [ -n "$(git --git-dir="$mirror" log -G"$expression" --perl-regexp --format=%h main 2>/dev/null)" ] \
		|| git --git-dir="$mirror" log --format='%B' main | grep -qP "$expression"; then
		echo "the copy still has $expression"; bad=1
	fi
done <"$words"
if ! cmp -s <(git ls-tree -r --name-only main) <(git --git-dir="$mirror" ls-tree -r --name-only main); then
	echo "the copy's files differ from main's"; bad=1
fi
[ "$bad" = 0 ] || { echo "not published"; exit 1; }
echo "checked: one address, no private words, the same files"
[ -n "$dry" ] && exit 0

# The repository, and the push.
if ! gh repo view "$repo" >/dev/null 2>&1; then
	gh repo create "$repo" --public --disable-wiki \
		--description "A carbon copy of Yuri's Revenge's gamemd.exe rebuilt as C++: no fixes, no optimizations. GPL-3.0."
fi
git --git-dir="$mirror" -c credential.helper= -c credential.helper='!gh auth git-credential' \
	push "https://github.com/$repo.git" main:main
echo "pushed https://github.com/$repo"
[ -n "$version" ] || exit 0

# The release.
out=$here/re/release/$version
[ -f "$out/notes.md" ] || { echo "no $out/notes.md: run tools/release.sh $version first"; exit 2; }
gh release create "v$version" --repo "$repo" --target "$public_tip" --title "YR OS $version" \
	--notes-file "$out/notes.md" "$out/YR-OS-$version-windows.zip" "$out/YR-OS-$version-linux.tar.gz" \
	"$out/SHA256SUMS.txt"
echo "released https://github.com/$repo/releases/tag/v$version"

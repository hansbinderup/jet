#!/usr/bin/env bash
# Checks that every commit subject in a range follows Conventional Commits,
# which release-please needs to pick the next version and write the changelog.
#
#   scripts/check-commits.sh origin/main..HEAD
#
# Format: <type>[(scope)][!]: <description>, e.g. "feat(cpp): add vcpkg port"
# or "fix!: reject empty lists". See CONTRIBUTING.md "Commit messages".
set -euo pipefail

range="${1:-origin/main..HEAD}"
types="feat|fix|perf|refactor|docs|test|build|ci|chore|style|revert"
pattern="^($types)(\([a-z0-9._/-]+\))?!?: [^ ].*"

bad=0
while IFS=$'\t' read -r sha subject; do
  [ -z "$sha" ] && continue
  if ! printf '%s' "$subject" | grep -Eq "$pattern"; then
    echo "::error::${sha:0:7} \"$subject\" is not a conventional commit subject"
    bad=1
  fi
done < <(git log --no-merges --format='%H%x09%s' "$range")

if [ "$bad" -ne 0 ]; then
  echo
  echo "Use <type>[(scope)][!]: <description>, where type is one of: ${types//|/, }."
  echo "feat: and fix: show up in the changelog and bump the version; add ! for a breaking change."
  echo "Fix the messages with git rebase -i, then force-push the branch."
  exit 1
fi
echo "All commit subjects are conventional."

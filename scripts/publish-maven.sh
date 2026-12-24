#!/usr/bin/env bash
# Signs the Maven package that generator/package.py built and publishes it to Maven Central through
# the Central Portal API. Run by release.yml. Needs SIGNING_KEY, SIGNING_PASSWORD, CENTRAL_USERNAME
# and CENTRAL_PASSWORD; see CONTRIBUTING.md, "One-time setup".
#
# --bundle-only stops after writing the signed bundle to build/maven-bundle.zip.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${SIGNING_KEY:?set SIGNING_KEY to the ASCII-armored private key}"

package=dist/packages/kotlin
version=$(cat version.txt)
bundle=$PWD/build/maven-bundle.zip
rm -rf "$package/build/repo" "$bundle"
mkdir -p build
gradle --quiet --project-dir "$package" publish
ls "$package/build/repo/io/github/hansbinderup/jet-lang-runtime/$version"/*.jar.asc >/dev/null  # signed?
(cd "$package/build/repo" && zip --quiet --recurse-paths "$bundle" . --exclude '*maven-metadata.xml*')
if [ "${1:-}" = --bundle-only ]; then exit 0; fi

api=https://central.sonatype.com/api/v1/publisher
auth="Authorization: Bearer $(printf '%s:%s' "$CENTRAL_USERNAME" "$CENTRAL_PASSWORD" | base64 --wrap=0)"
id=$(curl --fail-with-body --silent --show-error --header "$auth" --form "bundle=@$bundle" \
  "$api/upload?name=jet-lang-runtime-$version&publishingType=AUTOMATIC")
echo "uploaded as deployment $id"

# Central checks the files before it publishes them, which takes a few minutes.
for _ in $(seq 60); do
  status=$(curl --fail-with-body --silent --show-error --header "$auth" --request POST "$api/status?id=$id")
  state=$(echo "$status" | python3 -c 'import json, sys; print(json.load(sys.stdin)["deploymentState"])')
  echo "$state"
  case $state in
    PUBLISHING | PUBLISHED) exit 0 ;;
    FAILED) echo "$status" >&2; exit 1 ;;
  esac
  sleep 10
done
echo "still $state after 10 minutes; see https://central.sonatype.com/publishing/deployments" >&2
exit 1

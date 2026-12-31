#!/usr/bin/env bash
#
# Download everything that the tests need into the folder .tools/ of this project.
# Nothing is installed in your system. To undo it, delete .tools/.
#
# Everything has a fixed version. Renode and the SVD file also have a known SHA-256,
# a fingerprint of the file. If one byte is different, the script stops.

set -euo pipefail  # stop at the first error, also at an unknown variable
cd "$(dirname "$0")/.."

RENODE=1.17.1
RENODE_URL=https://github.com/renode/renode/releases/download/v$RENODE

# There is one portable Renode for each kind of computer. The fingerprints are
# from the release page: https://github.com/renode/renode/releases/tag/v1.17.1
case "$(uname -s) $(uname -m)" in
"Linux x86_64")
    RENODE_FILE=renode-$RENODE.linux-portable.tar.gz
    RENODE_SHA256=ac94177678f0ad8f76f0a95bb1b8ad666b448d9a71545b1a06c80b3a847f8d9c
    ;;
"Linux aarch64")
    RENODE_FILE=renode-$RENODE.linux-arm64-portable.tar.gz
    RENODE_SHA256=b5f3a084a760d9efb27655bf0e6e030b81a1265801ea1104e0fdf0ca43b5100e
    ;;
"Darwin arm64")
    RENODE_FILE=renode-$RENODE.osx-arm64-portable.dmg
    RENODE_SHA256=4582bf2e2e7b9e413559dac9c87839cd4067c7da37890765011c692e44561e60
    ;;
*)
    echo "Renode $RENODE has no portable version for $(uname -s) $(uname -m)." >&2
    exit 1
    ;;
esac

# The SVD file: the names and addresses of all registers of the STM32F407.
SVD_COMMIT=c65f8551e57c770344d229dcaa0bf838fa29aff4
SVD_URL=https://raw.githubusercontent.com/cmsis-svd/cmsis-svd-data/$SVD_COMMIT/data/STMicro/STM32F407.svd
SVD_SHA256=e2afca4f03f654225886d8508551cb7ac8f3c95ee28f18953aad466ecb56e6d6

download() {  # download URL FILE SHA256
    echo "Downloading $2"
    curl --fail --location --silent --show-error --output "$2" "$1"
    # Linux has sha256sum, macOS has shasum.
    if command -v sha256sum > /dev/null; then
        actual=$(sha256sum "$2")
    else
        actual=$(shasum -a 256 "$2")
    fi
    if [ "${actual%% *}" != "$3" ]; then
        echo "$2 has a wrong SHA-256. Do not use it." >&2
        rm "$2"
        exit 1
    fi
}

rm -rf .tools
mkdir .tools

# ---- Python packages: versions that Renode's test runner knows, plus cryptography ----
# These versions work with every Python from 3.9 to 3.14.

python3 -m venv .tools/venv
.tools/venv/bin/pip install --quiet \
    robotframework==6.1 psutil==5.9.4 pyyaml==6.0.3 cryptography==51.0.1

# ---- register names ----

download "$SVD_URL" .tools/STM32F407.svd "$SVD_SHA256"

# ---- Renode ----

download "$RENODE_URL/$RENODE_FILE" ".tools/$RENODE_FILE" "$RENODE_SHA256"
case "$RENODE_FILE" in
*.tar.gz)
    mkdir .tools/renode
    tar -xzf ".tools/$RENODE_FILE" -C .tools/renode --strip-components=1
    ;;
*.dmg)
    # A disk image: mount it, copy the app out of it, unmount it.
    mkdir .tools/dmg
    hdiutil attach -quiet -nobrowse -readonly -mountpoint .tools/dmg ".tools/$RENODE_FILE"
    cp -R .tools/dmg/Renode.app .tools/
    hdiutil detach -quiet .tools/dmg
    ln -s Renode.app/Contents/MacOS .tools/renode
    ;;
esac
rm ".tools/$RENODE_FILE"

touch .tools/ready
echo "Done. Next: make test"

#!/bin/zsh
# Signs a board's update.json for its Wi-Fi updates (src/ota.h, "Signed updates"): writes update.json.sig beside it,
# the signature in hex (ECDSA P-256 over SHA-256, DER), with the key that signs the Mac and Windows updates
# (tools/sign_update.sh), and checks it against the public key the boards carry (src/update_key.h). A board takes
# nothing from an update.json whose signature doesn't check out, so a release without this would never install.
# tools/build_knomi_web.sh and build_xl_web.sh run it.
#   zsh tools/sign_update_json.sh web/knomi/update.json
set -e
cd "$(dirname "$0")/.."
JSON=${1:?the update.json to sign}
KEY=${POKEKNOMIGOCHI_SIGNING_KEY:-$HOME/.config/pokeknomigochi/update-signing-key.pem}
[ -f "$KEY" ] || { echo "no signing key at $KEY: the boards would take nothing from this update.json"; exit 1; }
[ -f "$JSON" ] || { echo "no $JSON"; exit 1; }
# the key that signs must be the one the boards carry
WANT=$(openssl ec -in "$KEY" -pubout -outform DER 2>/dev/null | tail -c 65 | xxd -p | tr -d '\n')
HAVE=$(grep 'UPDATE_PUBLIC_KEY\[' src/update_key.h | grep -o '0x[0-9a-f][0-9a-f]' | sed 's/0x//' | tr -d '\n')
[ "$WANT" = "$HAVE" ] || { echo "update_key.h does not match the signing key"; exit 1; }
SIG=$(mktemp)
PUB=$(mktemp)
openssl dgst -sha256 -sign "$KEY" -out "$SIG" "$JSON"
xxd -p "$SIG" | tr -d '\n' > "$JSON.sig"
echo >> "$JSON.sig"
# checked as a board checks it: the hex back to bytes, against the public key alone
openssl ec -in "$KEY" -pubout -out "$PUB" 2>/dev/null
xxd -r -p "$JSON.sig" > "$SIG"
openssl dgst -sha256 -verify "$PUB" -signature "$SIG" "$JSON" >/dev/null || { echo "$JSON.sig doesn't check out"; rm -f "$SIG" "$PUB"; exit 1; }
rm -f "$SIG" "$PUB"
echo "signed $JSON ($(wc -c < "$JSON" | tr -d ' ') bytes)"

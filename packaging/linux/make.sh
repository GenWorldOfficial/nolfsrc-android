#!/bin/bash
# make.sh <out/linux/nolf> <NOLF-Linux-Installer.run>: one file that unpacks
# itself and runs install.sh (which it is packed with).
set -e
HERE=$(cd "$(dirname "$0")" && pwd); P=$(realpath "$1"); OUT=$(realpath -m "$2")
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
cp -r "$P" "$T/program"; cp "$HERE/../NOTICE.txt" "$T/program/"; cp "$HERE/install.sh" "$T/"
tar -C "$T" --owner=0 --group=0 -czf "$T.tgz" program install.sh
cat > "$OUT" <<'EOF'
#!/bin/bash
# No One Lives Forever, an unofficial build: the installer. Run it, or
#   bash NOLF-Linux-Installer.run --game <your NOLF folder> [--dir <where>] [--yes]
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
tail -n +9 "$0" | tar -xz -C "$T" || { echo "This file is damaged. Please download it again."; exit 1; }
bash "$T/install.sh" "$@"
exit $?
EOF
cat "$T.tgz" >> "$OUT"; rm "$T.tgz"; chmod +x "$OUT"; ls -la "$OUT"

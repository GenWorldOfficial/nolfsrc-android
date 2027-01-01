#!/bin/bash
# update.sh -- tests of what the updater believes (nolfplat_update.cpp), with a key made for it
set -e
cd "$(dirname "$0")/../.."
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
openssl genrsa -out $T/a.pem 4096 2>/dev/null; openssl genrsa -out $T/b.pem 4096 2>/dev/null
echo "#define UPDATE_KEY \"$(openssl rsa -in $T/a.pem -noout -modulus 2>/dev/null | cut -d= -f2 | tr A-F a-f)\"" > $T/key.h
cat > $T/t.cpp <<'E'
#include "nolfplat_update.h"
#include <stdarg.h>
#include <stdio.h>
std::string plat_Path(const char* p) { return p; }
std::string plat_ExeDir() { return "."; }
void plat_Log(const char* f, ...) {}
bool update_TestRead(const std::string&, const char*, const char*, UpdateInfo*, std::string*);
int main(int n, char** a)
{
    std::string s, why; int c; UpdateInfo u;
    FILE* f = fopen(a[1], "rb"); while ((c = getc(f)) != EOF) s += (char)c; fclose(f);
    if (update_TestRead(s, a[2], a[3], &u, &why)) printf("yes %s %s %u%s\n", u.version.c_str(), u.file.c_str(), u.nSize, u.bNeeded ? " needed" : "");
    else printf("no: %s\n", why.c_str());
}
E
g++ -std=gnu++17 -O1 -fsanitize=address,undefined -w -DNOLF_NATIVE -DNOLF_REALPATHS -include $T/key.h -Inative/include -Inative/plat $(pkg-config --cflags sdl2) \
    $T/t.cpp native/plat/nolfplat_update.cpp -o $T/t $(pkg-config --libs sdl2) -lpthread
H=$(printf '%064d' 7)
list() { printf 'NOLF update 1\nversion %s\nonline 1.0.98\nnote Hello\nfile windows NOLF-Windows-Setup.exe 55 %s\nfile linux %s 66 %s\n' "$1" $H "${2:-NOLF-Linux-Installer.run}" $H; }
sign() { cat $T/l; echo "signature $(openssl dgst -sha256 -sign $1 $T/l | xxd -p -c 2000)"; }
bad=0
is() { r=$($T/t $T/s "$2" "$3" 2>&1); case $r in $4) echo "ok   $1: $r";; *) echo "BAD  $1: $r"; bad=1;; esac; }
for i in 1 2 3 4 5; do list 1.0.$((98 + i)) > $T/l; sign $T/a.pem > $T/s; is "signed $i" 1.0.97 linux "yes 1.0.$((98 + i)) NOLF-Linux-Installer.run 66 needed"; done
list 1.0.99 > $T/l; sign $T/a.pem > $T/s
is "not needed" 1.0.98 windows "yes 1.0.99 NOLF-Windows-Setup.exe 55"; is "the same" 1.0.99 linux "no: this is the newest"; is "an older one" 1.1.0 linux "no: this is the newest"
is "another system" 1.0.97 mac "no: the list has nothing*"
sign $T/b.pem > $T/s; is "another key" 1.0.97 linux "no: *not signed*"
sign $T/a.pem | sed 's/ 66 / 67 /' > $T/s; is "changed" 1.0.97 linux "no: *not signed*"
sign $T/a.pem | sed '$s/.$/0/;' | sed '$s/signature ../signature 00/' > $T/s; is "changed signature" 1.0.97 linux "no: *not signed*"
{ cat $T/l; echo "signature $(printf '%01024d' 0)"; } > $T/s; is "signature of nothing" 1.0.97 linux "no: *not signed*"
{ cat $T/l; echo "signature $(printf '%01023d1' 0)"; } > $T/s; is "signature of one" 1.0.97 linux "no: *not signed*"
{ cat $T/l; echo "signature $(grep -o '"[0-9a-f]*"' $T/key.h | tr -d '"')"; } > $T/s; is "the key itself" 1.0.97 linux "no: *not signed*"
{ sign $T/a.pem; echo "version 9.9.9"; } > $T/s; is "more after it" 1.0.97 linux "no: *"
cp $T/l $T/s; is "no signature" 1.0.97 linux "no: *not one"; : > $T/s; is "nothing" 1.0.97 linux "no: *not one"
head -c 300 /dev/urandom > $T/s; is "rubbish" 1.0.97 linux "no: *not one"
list 1.0.99 ../../evil > $T/l; sign $T/a.pem > $T/s; is "a file elsewhere" 1.0.97 linux "no: *no sense"
list 1.0.x > $T/l; sign $T/a.pem > $T/s; is "no version" 1.0.97 linux "no: *nothing*"
[ $bad = 0 ] && echo "All as it should be"
exit $bad

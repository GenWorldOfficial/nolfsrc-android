#!/usr/bin/env python3
"""Writes native/include/nolf_gamedata.h: the parts of src/modern/data that
the modern build's menus need, as text in the program, for a game directory
that is an original one (GameButeMgr.cpp adds them to what it reads).

    python3 native/tools/gamedata.py
"""
import os, re
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
DATA = os.path.join(ROOT, 'src', 'modern', 'data')
SECTIONS = ['FolderInterface', 'FolderController', 'FolderBots', 'FolderBot', 'FolderJukebox',
            'FolderGameFit', 'FolderHostFit', 'FolderMultiFit']

def quoted(lines):
    return '\n'.join('\t"%s\\r\\n"' % l.rstrip().replace('\\', '\\\\').replace('"', '\\"') for l in lines)

sections = {}
now = None
for line in open(os.path.join(DATA, 'ATTRIBUTES', 'LAYOUT.txt.patch'), encoding='latin-1'):
    if not line.startswith('+') or line.startswith('+++'):
        now = None
        continue
    line = line[1:].rstrip()
    m = re.match(r'\[(\w+)\]', line)
    if m:
        now = m.group(1)
        sections[now] = []
    if now and line:
        sections[now].append(line)

# those that only the native program has
for line in open(os.path.join(DATA, 'native_layout.txt')):
    line = line.rstrip()
    m = re.match(r'\[(\w+)\]', line)
    if m:
        now = m.group(1)
        sections[now] = []
    if now and line and not line.startswith(';'):
        sections[now].append(line)

juke = open(os.path.join(DATA, 'files', 'ATTRIBUTES', 'Jukebox.txt'), encoding='latin-1').read()
juke = re.sub(r'/\*.*?\*/', '', juke, flags=re.S)
with open(os.path.join(ROOT, 'native', 'include', 'nolf_gamedata.h'), 'w', newline='\n') as f:
    f.write('// Made by native/tools/gamedata.py from src/modern/data; do not edit.\n\n')
    f.write('static const struct { const char* pTag; const char* pText; } s_NativeLayout[] =\n{\n')
    for s in SECTIONS:
        f.write('\t{ "[%s]",\n%s },\n' % (s, quoted(sections[s])))
    f.write('};\n\nstatic const char s_NativeJukebox[] =\n%s;\n' % quoted(l for l in juke.splitlines() if l.strip()))

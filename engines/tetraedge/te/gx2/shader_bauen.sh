#!/bin/sh
# Shader des GX2-Renderers der Syberia-Engine mit CafeGLSL uebersetzen und als
# Feld einbetten (12.12.2026). Das Ergebnis gx2_te_shader.h liegt im
# Quelltext, damit der Bau von ScummVM selbst ohne CafeGLSL auskommt.
set -e
cd "$(dirname "$0")"
# CafeGLSL (https://github.com/Exzap/CafeGLSL), Pfad ueber GLSL=... angeben
GLSL=${GLSL:-glslcompiler}
T=$(mktemp -d)
"$GLSL" -vs shader/te.vert -ps shader/te.frag -o $T/te.gsh
python3 - "$T" <<'PY'
import sys
d = open(sys.argv[1] + "/te.gsh", "rb").read()
aus = ["/* erzeugt von shader_bauen.sh - nicht von Hand aendern */", "#ifndef TETRAEDGE_GX2_TE_SHADER_H", "#define TETRAEDGE_GX2_TE_SHADER_H",
       "static const unsigned char gx2_te_gsh[] __attribute__((aligned(64))) = {"]
for i in range(0, len(d), 24):
    aus.append("  " + ",".join(str(b) for b in d[i:i + 24]) + ",")
aus += ["};", "#endif"]
open("gx2_te_shader.h", "w").write("\n".join(aus) + "\n")
print("gx2_te_shader.h:", len(d), "Bytes")
PY
rm -rf $T

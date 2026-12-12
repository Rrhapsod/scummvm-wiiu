#!/bin/sh
# Shader des GX2-Renderers mit CafeGLSL uebersetzen und als Feld einbetten
# (11.12.2026). Das Ergebnis gx2_shader.h liegt im Quelltext, damit der Bau
# von ScummVM selbst ohne CafeGLSL auskommt. Nach jeder Aenderung an
# shader/*.vert|frag neu laufen lassen.
set -e
cd "$(dirname "$0")"
# CafeGLSL (https://github.com/Exzap/CafeGLSL), Pfad ueber GLSL=... angeben
GLSL=${GLSL:-glslcompiler}
T=$(mktemp -d)
# Name  Eckenprogramm  Punktprogramm
PAARE="actor:actor:actor actorlicht:actorlicht:actor sprite:sprite:actor hinter:hinter:hinter
text:text:text emerg:emerg:emerg prim:prim:prim smush:smush:smush schatten:schatten:weiss dimplane:dimplane:dimplane
gfigur:gfigur:gfigur gfigurlicht:gfigurlicht:gfigur gdim:gdim:gdim"
for p in $PAARE; do
  n=${p%%:*}; r=${p#*:}; v=${r%%:*}; f=${r#*:}
  "$GLSL" -vs shader/$v.vert -ps shader/$f.frag -o $T/$n.gsh >/dev/null
done
python3 - "$T" $PAARE <<'PY'
import sys
t = sys.argv[1]
namen = [p.split(":")[0] for p in sys.argv[2:]]
aus = ["/* erzeugt von shader_bauen.sh - nicht von Hand aendern */", "#ifndef GRIM_GX2_SHADER_H", "#define GRIM_GX2_SHADER_H"]
for n in namen:
    d = open("%s/%s.gsh" % (t, n), "rb").read()
    aus.append("static const unsigned char gx2_%s_gsh[] __attribute__((aligned(64))) = {" % n)
    for i in range(0, len(d), 24):
        aus.append("  " + ",".join(str(b) for b in d[i:i + 24]) + ",")
    aus.append("};")
aus.append("#endif")
open("gx2_shader.h", "w").write("\n".join(aus) + "\n")
print("gx2_shader.h:", ", ".join(namen))
PY
rm -rf $T

#!/bin/bash
# Gyártási fájlok a JLCPCB-hez (D106): laponként Gerber + fúrás egy zipben → hardware/out/gyartas/
#   hardware/gen/gyartas.sh [lap ...]      (alapból mind a négy)
# Beállítások a JLC KiCad-útmutatója szerint: Protel-kiterjesztések, X2 és netlista nélkül, a szitanyomat a
# maszknyílásokból kivonva, Excellon mm / tizedes, PTH és NPTH külön fájlban, ovális furat „alternate” módban.
# A rendelésnél: 4 réteg, 1,6 mm, HASL, belső réz a D107 szerint; egy közös stencil a négy laphoz (gen/kozos_stencil.py, D107).
set -e
H=$(cd "$(dirname "$0")/.." && pwd); cd "$H"
K="timeout 300 flatpak run --command=kicad-cli org.kicad.KiCad"
D=$(date +%F)
LAPOK=${*:-vezerlo led-modul rele-modul bemeneti-modul}
mkdir -p out/gyartas
for B in $LAPOK; do
  T="out/gyartas/$B-$D"; rm -rf "$T"; mkdir -p "$T"
  $K pcb export gerbers --layers F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts \
     --no-x2 --no-netlist --subtract-soldermask --precision 6 --check-zones -o "$T/" "$B/$B.kicad_pcb" >/dev/null
  $K pcb export drill --format excellon --excellon-units mm --excellon-zeros-format decimal --excellon-oval-format alternate \
     --excellon-separate-th --generate-map --map-format gerberx2 -o "$T/" "$B/$B.kicad_pcb" >/dev/null
  (cd out/gyartas && rm -f "modularis-$B-gerber-$D.zip" && zip -qj "modularis-$B-gerber-$D.zip" "$B-$D"/*)
  echo "$B: $(ls "$T" | wc -l) fájl → out/gyartas/modularis-$B-gerber-$D.zip"
done

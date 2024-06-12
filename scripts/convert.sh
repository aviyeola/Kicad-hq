#!/bin/bash

export KICAD6_3DMODEL_DIR="C:\Program Files\KiCad\8.0\share\kicad\3dmodels"
export KICAD7_3DMODEL_DIR="C:\Program Files\KiCad\8.0\share\kicad\3dmodels"
export KICAD8_3DMODEL_DIR="C:\Program Files\KiCad\8.0\share\kicad\3dmodels"

kicad-cli pcb export glb ./complex_hierarchy.kicad_pcb  --subst-models  --include-tracks
kicad-cli pcb export glb ./video.kicad_pcb  --subst-models  --include-tracks
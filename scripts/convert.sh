#!/bin/bash

# ./scripts/convert.sh &> "`date`.log"

export WORK_DIR="/home/kicad/code/kicad/.kdev4"
export LARGE_DIR="$WORK_DIR/large"
export VIDEO_DIR="$WORK_DIR/video"
export complex_hierarchy="$WORK_DIR/complex_hierarchy"



kicad-cli pcb export glb $LARGE_DIR/MiniPC.kicad_pcb  --subst-models   -o $LARGE_DIR/MiniPC.glb

gltfpack -i $LARGE_DIR/MiniPC.glb   -v -cc  -tc  -ts  0.5 -o $LARGE_DIR/MiniPC.packed.glb

kicad-cli pcb export glb $VIDEO_DIR/video.kicad_pcb  --subst-models   -o $VIDEO_DIR/video.glb

gltfpack -i $VIDEO_DIR/video.glb   -v -cc  -tc  -ts  0.5 -o $VIDEO_DIR/video.packed.glb

kicad-cli pcb export glb $complex_hierarchy/complex_hierarchy.kicad_pcb  --subst-models   -o $complex_hierarchy/complex_hierarchy.glb

gltfpack -i $complex_hierarchy/complex_hierarchy.glb   -v -cc  -tc  -ts  0.5 -o $complex_hierarchy/complex_hierarchy.packed.glb

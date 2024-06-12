#!/bin/bash

kicad-cli pcb export glb /home/kicad/code/kicad/.kdev4/large/MiniPC.kicad_pcb  --subst-models  --include-tracks

gltfpack -i MiniPC.glb   -v -cc  -tc  -ts  0.5 -o MiniPC.packed.glb

kicad-cli pcb export glb /home/kicad/code/kicad/.kdev4/video/video.kicad_pcb  --subst-models  --include-tracks

gltfpack -i video.glb   -v -cc  -tc  -ts  0.5 -o video.packed.glb

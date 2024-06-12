#!/bin/bash

kicad-cli pcb export glb /home/kicad/code/kicad/.kdev4/large/MiniPC.kicad_pcb  --subst-models  --include-tracks

kicad-cli pcb export glb /home/kicad/code/kicad/.kdev4/video/video.kicad_pcb  --subst-models  --include-tracks
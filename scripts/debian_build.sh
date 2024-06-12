#!/bin/bash

sudo sh -c '
    cmake -G Ninja \
    -S . \
    -B build/linux \
    -DCMAKE_BUILD_TYPE=Release \
    -DKICAD_SCRIPTING_WXPYTHON=ON \
    -DKICAD_USE_OCC=ON \
    -DKICAD_SPICE=ON \
    -DKICAD_BUILD_I18N=ON \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DKICAD_USE_CMAKE_FINDPROTOBUF=ON ;
    cmake --build build/linux ; \
    cmake --install build/linux ; '
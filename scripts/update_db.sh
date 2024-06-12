#! /bin/sh

PROJECT_ROOT=`git rev-parse --show-toplevel`

BUILD_ROOT="$PROJECT_ROOT/build"

BIN_DIR="$BUILD_ROOT/out/bin/"

PYTHON_EXE="$BIN_DIR/python"

VCPKG_INSTALL_ROOT="$BUILD_ROOT/vcpkg_installed"


for i in  `find . -iname "*.pdb" |grep -v vcpkg_installed | grep -v build/out/bin ` ;do cp $i $BIN_DIR  ; done




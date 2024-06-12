#!/bin/bash

sudo sh -c '
    cmake --preset linux-release;\
    cmake --build build/linux ; \
    cmake --install build/linux ; '
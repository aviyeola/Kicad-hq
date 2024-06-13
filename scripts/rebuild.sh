#!/bin/bash

sudo sh -c '
    cmake --build build/linux ; \
    cmake --install build/linux ; '
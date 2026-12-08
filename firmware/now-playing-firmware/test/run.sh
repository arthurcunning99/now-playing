#!/bin/bash
# Renders preview frames for the sample covers. Usage: ./run.sh COVERS_DIR
C=$1; args=()
add(){ local s; s=$(python3 -I prep.py "$C/$1.jpg" "$1.raw"); args+=("$1.raw" ${s% *} ${s#* } "$1.ppm" k "$2" "$3" "$4"); }
add kind-of-blue 1959 "Miles Davis" "Kind of Blue"
add revolver 1966 "The Beatles" "Revolver"
add dark-side 1973 "Pink Floyd" "The Dark Side of the Moon"
add thriller 1982 "Michael Jackson" "Thriller"
add stone-roses 1989 "The Stone Roses" "The Stone Roses"
add nevermind 1991 "Nirvana" "Nevermind (Remastered)"
add in-rainbows 2007 "Radiohead" "In Rainbows"
add currents 2015 "Tame Impala" "Currents"
add happier 2024 "Billie Eilish" "HIT ME HARD AND SOFT"
add rumours 0 "Fleetwood Mac" "Rumours"
./host_test "${args[@]}"

#  Export FP ODB


## CMD


### VERSION 1

./kicad-cli.exe pcb export ipc2581 --project ./complex_hierarchy.kicad_pro ./complex_hierarchy.kicad_pcb -o ./config.json


example config.json

```json
[
    {
        "Reverb_BTDR-1H": {
            "description": "Sample footprint for testing",
            "layer": "F.Cu",
            "position": {
                "x": 0,
                "y": 0
            },
            "orientation": 0
        }
    }
]

```

example fp-lib-table

```c

(fp_lib_table
  (lib (name "dfm")(type "KiCad")(uri "C:/code/Audio_Module.pretty")(options "")(descr ""))
)

```



### VERSION 2

./kicad-cli.exe pcb export ipc2581 ./Reverb_BTDR-1V.kicad_mod -o ./config.json

The config.json file is optional.


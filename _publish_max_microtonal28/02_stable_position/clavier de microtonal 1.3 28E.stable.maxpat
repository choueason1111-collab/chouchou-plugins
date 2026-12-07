{
  "patcher": {
    "fileversion": 1,
    "appversion": {
      "major": 9,
      "minor": 1,
      "revision": 5,
      "architecture": "x64",
      "modernui": 1
    },
    "classnamespace": "box",
    "rect": [
      100.0,
      80.0,
      1100.0,
      770
    ],
    "title": "clavier de microtonal 1.3 28E stable",
    "boxes": [
      {
        "box": {
          "id": "tip-keyrepeat",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            16,
            900,
            20
          ],
          "text": "Réglages Système → Clavier → Répétition des touches : Désactivé. Après build : changer les cases Hz / POSITION (pas le texte de l'objet).",
          "presentation": 1,
          "presentation_rect": [
            40,
            16,
            900,
            20
          ]
        }
      },
      {
        "box": {
          "id": "obj-3",
          "maxclass": "newobj",
          "numinlets": 0,
          "numoutlets": 0,
          "patching_rect": [
            40,
            68,
            70,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            68,
            70,
            22
          ],
          "text": "mt.octave"
        }
      },
      {
        "box": {
          "id": "obj-4",
          "maxclass": "button",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            140,
            66,
            24,
            24
          ],
          "presentation": 1,
          "presentation_rect": [
            140,
            66,
            24,
            24
          ]
        }
      },
      {
        "box": {
          "id": "obj-5",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            170,
            68,
            220,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            170,
            68,
            220,
            20
          ],
          "text": "bang = reload base freqs"
        }
      },
      {
        "box": {
          "id": "obj-6",
          "lastchannelcount": 0,
          "maxclass": "live.gain~",
          "numinlets": 2,
          "numoutlets": 5,
          "outlettype": [
            "signal",
            "signal",
            "",
            "float",
            "list"
          ],
          "parameter_enable": 1,
          "patching_rect": [
            40,
            550,
            48,
            140
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            550,
            48,
            140
          ],
          "saved_attribute_attributes": {
            "valueof": {
              "parameter_longname": "live.gain~[1]",
              "parameter_mmax": 6.0,
              "parameter_mmin": -70.0,
              "parameter_modmode": 0,
              "parameter_shortname": "live.gain~[1]",
              "parameter_type": 0,
              "parameter_unitstyle": 4
            }
          },
          "varname": "live.gain~[1]"
        }
      },
      {
        "box": {
          "id": "obj-7",
          "maxclass": "ezdac~",
          "numinlets": 2,
          "numoutlets": 0,
          "patching_rect": [
            110,
            640,
            45,
            45
          ],
          "presentation": 1,
          "presentation_rect": [
            110,
            640,
            45,
            45
          ]
        }
      },
      {
        "box": {
          "id": "obj-8",
          "maxclass": "scope~",
          "numinlets": 2,
          "numoutlets": 0,
          "patching_rect": [
            200,
            550,
            200,
            70
          ],
          "presentation": 1,
          "presentation_rect": [
            200,
            550,
            200,
            70
          ]
        }
      },
      {
        "box": {
          "id": "obj-9",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            40,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 39 53.836008"
        }
      },
      {
        "box": {
          "id": "obj-10",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            160,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            160,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 29 52.519644"
        }
      },
      {
        "box": {
          "id": "obj-11",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            280,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            280,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 35 51.235468"
        }
      },
      {
        "box": {
          "id": "obj-12",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            400,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            400,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 41 49.982691"
        }
      },
      {
        "box": {
          "id": "obj-13",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            520,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            520,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 44 48.760546"
        }
      },
      {
        "box": {
          "id": "obj-14",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            640,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            640,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 25 47.568285"
        }
      },
      {
        "box": {
          "id": "obj-15",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            760,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            760,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 31 46.405175"
        }
      },
      {
        "box": {
          "id": "obj-16",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            880,
            118,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            880,
            118,
            110,
            22
          ],
          "text": "mt.key.stable 37 45.270506"
        }
      },
      {
        "box": {
          "id": "obj-17",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            40,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 47 44.163581"
        }
      },
      {
        "box": {
          "id": "obj-18",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            160,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            160,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 28 43.083721"
        }
      },
      {
        "box": {
          "id": "obj-19",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            280,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            280,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 34 42.030266"
        }
      },
      {
        "box": {
          "id": "obj-20",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            400,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            400,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 40 41.002568"
        }
      },
      {
        "box": {
          "id": "obj-21",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            520,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            520,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 43 40"
        }
      },
      {
        "box": {
          "id": "obj-22",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            640,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            640,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 26 39.021946"
        }
      },
      {
        "box": {
          "id": "obj-23",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            760,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            760,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 32 38.067806"
        }
      },
      {
        "box": {
          "id": "obj-24",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            880,
            188,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            880,
            188,
            110,
            22
          ],
          "text": "mt.key.stable 38 37.136997"
        }
      },
      {
        "box": {
          "id": "obj-25",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            40,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 46 36.228947"
        }
      },
      {
        "box": {
          "id": "obj-26",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            160,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            160,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 22 35.3431"
        }
      },
      {
        "box": {
          "id": "obj-27",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            280,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            280,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 16 34.478913"
        }
      },
      {
        "box": {
          "id": "obj-28",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            400,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            400,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 4 33.635857"
        }
      },
      {
        "box": {
          "id": "obj-29",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            520,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            520,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 45 32.813414"
        }
      },
      {
        "box": {
          "id": "obj-30",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            640,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            640,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 23 32.011082"
        }
      },
      {
        "box": {
          "id": "obj-31",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            760,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            760,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 17 31.228367"
        }
      },
      {
        "box": {
          "id": "obj-32",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            880,
            258,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            880,
            258,
            110,
            22
          ],
          "text": "mt.key.stable 5 30.464791"
        }
      },
      {
        "box": {
          "id": "obj-33",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            40,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 11 29.72"
        }
      },
      {
        "box": {
          "id": "obj-34",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            160,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            160,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 21 28.993194"
        }
      },
      {
        "box": {
          "id": "obj-35",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            280,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            280,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 15 28.284271"
        }
      },
      {
        "box": {
          "id": "obj-36",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            400,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            400,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 3 27.592682"
        }
      },
      {
        "box": {
          "id": "obj-37",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            520,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            520,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 9 26.918004"
        }
      },
      {
        "box": {
          "id": "obj-38",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            640,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            640,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 20 26.26"
        }
      },
      {
        "box": {
          "id": "obj-39",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            760,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            760,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 14 25.617734"
        }
      },
      {
        "box": {
          "id": "obj-40",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            880,
            328,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            880,
            328,
            110,
            22
          ],
          "text": "mt.key.stable 2 24.991345"
        }
      },
      {
        "box": {
          "id": "obj-41",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            40,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 8 24.380273"
        }
      },
      {
        "box": {
          "id": "obj-42",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            160,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            160,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 19 23.784142"
        }
      },
      {
        "box": {
          "id": "obj-43",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            280,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            280,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 13 23.202588"
        }
      },
      {
        "box": {
          "id": "obj-44",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            400,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            400,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 1 22.635253"
        }
      },
      {
        "box": {
          "id": "obj-45",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            520,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            520,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 7 22.08179"
        }
      },
      {
        "box": {
          "id": "obj-46",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            640,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            640,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 18 21.541861"
        }
      },
      {
        "box": {
          "id": "obj-47",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            760,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            760,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 12 21.015133"
        }
      },
      {
        "box": {
          "id": "obj-48",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            880,
            398,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            880,
            398,
            110,
            22
          ],
          "text": "mt.key.stable 0 20.501284"
        }
      },
      {
        "box": {
          "id": "obj-49",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            468,
            110,
            22
          ],
          "presentation": 0,
          "presentation_rect": [
            40,
            468,
            110,
            22
          ],
          "text": "mt.key.stable 6 20"
        }
      },
      {
        "box": {
          "id": "obj-51",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            110,
            580,
            40,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            110,
            580,
            40,
            22
          ],
          "text": "tanh~"
        }
      },
      {
        "box": {
          "id": "obj-52",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            110,
            550,
            55,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            110,
            550,
            55,
            22
          ],
          "text": "*~ 0.85"
        }
      },
      {
        "box": {
          "id": "obj-53",
          "maxclass": "newobj",
          "numinlets": 3,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            110,
            610,
            72,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            110,
            610,
            72,
            22
          ],
          "text": "clip~ -1. 1."
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-9",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            100,
            40,
            18
          ],
          "text": "Ù"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-10",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            160,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            100,
            40,
            18
          ],
          "text": "À"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-11",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            280,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            100,
            40,
            18
          ],
          "text": "p"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-12",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            400,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            100,
            40,
            18
          ],
          "text": "m"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-13",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            520,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            100,
            40,
            18
          ],
          "text": "="
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-14",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            640,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            100,
            40,
            18
          ],
          "text": "Ç"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-15",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            760,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            100,
            40,
            18
          ],
          "text": "o"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-16",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            880,
            100,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            100,
            40,
            18
          ],
          "text": "l"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-17",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            170,
            40,
            18
          ],
          "text": ":"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-18",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            160,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            170,
            40,
            18
          ],
          "text": "!"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-19",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            280,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            170,
            40,
            18
          ],
          "text": "i"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-20",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            400,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            170,
            40,
            18
          ],
          "text": "k"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-21",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            520,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            170,
            40,
            18
          ],
          "text": ";"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-22",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            640,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            170,
            40,
            18
          ],
          "text": "È"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-23",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            760,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            170,
            40,
            18
          ],
          "text": "u"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-24",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            880,
            170,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            170,
            40,
            18
          ],
          "text": "j"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-25",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            240,
            40,
            18
          ],
          "text": ","
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-26",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            160,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            240,
            40,
            18
          ],
          "text": "§"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-27",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            280,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            240,
            40,
            18
          ],
          "text": "y"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-28",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            400,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            240,
            40,
            18
          ],
          "text": "h"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-29",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            520,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            240,
            40,
            18
          ],
          "text": "n"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-30",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            640,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            240,
            40,
            18
          ],
          "text": "("
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-31",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            760,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            240,
            40,
            18
          ],
          "text": "t"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-32",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            880,
            240,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            240,
            40,
            18
          ],
          "text": "g"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-33",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            310,
            40,
            18
          ],
          "text": "b"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-34",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            160,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            310,
            40,
            18
          ],
          "text": "'"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-35",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            280,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            310,
            40,
            18
          ],
          "text": "r"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-36",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            400,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            310,
            40,
            18
          ],
          "text": "f"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-37",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            520,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            310,
            40,
            18
          ],
          "text": "v"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-38",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            640,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            310,
            40,
            18
          ],
          "text": "\""
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-39",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            760,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            310,
            40,
            18
          ],
          "text": "e"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-40",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            880,
            310,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            310,
            40,
            18
          ],
          "text": "d"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-41",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            380,
            40,
            18
          ],
          "text": "c"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-42",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            160,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            380,
            40,
            18
          ],
          "text": "É"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-43",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            280,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            380,
            40,
            18
          ],
          "text": "z"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-44",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            400,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            380,
            40,
            18
          ],
          "text": "s"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-45",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            520,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            380,
            40,
            18
          ],
          "text": "x"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-46",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            640,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            380,
            40,
            18
          ],
          "text": "&"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-47",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            760,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            380,
            40,
            18
          ],
          "text": "a"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-48",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            880,
            380,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            380,
            40,
            18
          ],
          "text": "q"
        }
      },
      {
        "box": {
          "fontface": 1,
          "fontsize": 11.0,
          "id": "symlab-obj-49",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            450,
            40,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            450,
            40,
            18
          ],
          "text": "w"
        }
      },
      {
        "box": {
          "id": "probe-key",
          "maxclass": "newobj",
          "numinlets": 0,
          "numoutlets": 4,
          "outlettype": [
            "int",
            "int",
            "int",
            "int"
          ],
          "patching_rect": [
            420,
            550,
            40,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            420,
            550,
            40,
            22
          ],
          "text": "key"
        }
      },
      {
        "box": {
          "id": "probe-n0",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            420,
            598,
            70,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            420,
            598,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "probe-n1",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            500,
            598,
            70,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            500,
            598,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "bgcolor2": [
            0.9176470588235294,
            0.8509803921568627,
            1.0,
            1.0
          ],
          "bgfillcolor_angle": 270.0,
          "bgfillcolor_autogradient": 0.0,
          "bgfillcolor_color": [
            0.03137254901960784,
            0.03529411764705882,
            0.03529411764705882,
            1.0
          ],
          "bgfillcolor_color1": [
            0.9176470588235294,
            0.8509803921568627,
            1.0,
            1.0
          ],
          "bgfillcolor_color2": [
            0.17254901960784313,
            0.17254901960784313,
            0.17254901960784313,
            1.0
          ],
          "bgfillcolor_proportion": 0.5,
          "bgfillcolor_type": "color",
          "gradient": 1,
          "id": "probe-sym",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            600,
            598,
            50,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            600,
            598,
            50,
            22
          ],
          "text": "w"
        }
      },
      {
        "box": {
          "id": "probe-js",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            660,
            550,
            160,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            660,
            550,
            160,
            22
          ],
          "saved_object_attributes": {
            "filename": "symbole_partition.js",
            "parameter_enable": 0
          },
          "text": "js symbole_partition.js"
        }
      },
      {
        "box": {
          "id": "probe-set",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            660,
            628,
            70,
            22
          ],
          "presentation": 1,
          "presentation_rect": [
            660,
            628,
            70,
            22
          ],
          "text": "set $1"
        }
      },
      {
        "box": {
          "id": "probe-lab-u",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            420,
            578,
            70.0,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            420,
            578,
            70.0,
            18
          ],
          "text": "Unicode"
        }
      },
      {
        "box": {
          "id": "probe-lab-p",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            500,
            578,
            90.0,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            500,
            578,
            90.0,
            18
          ],
          "text": "POSITION"
        }
      },
      {
        "box": {
          "id": "probe-lab-s",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            600,
            578,
            70.0,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            600,
            578,
            70.0,
            18
          ],
          "text": "symbole"
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-9",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-9",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            90,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            90,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-9",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            164,
            45,
            18
          ],
          "text": "39",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-9",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            90,
            164,
            45,
            18
          ],
          "text": "53.836008",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-10",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            160,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-10",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            210,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            210,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-10",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            164,
            45,
            18
          ],
          "text": "29",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-10",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            210,
            164,
            45,
            18
          ],
          "text": "52.519644",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-11",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            280,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-11",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            330,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            330,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-11",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            280,
            164,
            45,
            18
          ],
          "text": "35",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-11",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            330,
            164,
            45,
            18
          ],
          "text": "51.235468",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-12",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            400,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-12",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            450,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            450,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-12",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            400,
            164,
            45,
            18
          ],
          "text": "41",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-12",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            450,
            164,
            45,
            18
          ],
          "text": "49.982691",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-13",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            520,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-13",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            570,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            570,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-13",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            520,
            164,
            45,
            18
          ],
          "text": "44",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-13",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            570,
            164,
            45,
            18
          ],
          "text": "48.760546",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-14",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            640,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-14",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            690,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            690,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-14",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            640,
            164,
            45,
            18
          ],
          "text": "25",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-14",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            690,
            164,
            45,
            18
          ],
          "text": "47.568285",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-15",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            760,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-15",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            810,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            810,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-15",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            760,
            164,
            45,
            18
          ],
          "text": "31",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-15",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            810,
            164,
            45,
            18
          ],
          "text": "46.405175",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-16",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            880,
            142,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            142,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-16",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            930,
            142,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            930,
            142,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-16",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            880,
            164,
            45,
            18
          ],
          "text": "37",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-16",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            930,
            164,
            45,
            18
          ],
          "text": "45.270506",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-17",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-17",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            90,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            90,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-17",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            234,
            45,
            18
          ],
          "text": "47",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-17",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            90,
            234,
            45,
            18
          ],
          "text": "44.163581",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-18",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            160,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-18",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            210,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            210,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-18",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            234,
            45,
            18
          ],
          "text": "28",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-18",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            210,
            234,
            45,
            18
          ],
          "text": "43.083721",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-19",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            280,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-19",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            330,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            330,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-19",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            280,
            234,
            45,
            18
          ],
          "text": "34",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-19",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            330,
            234,
            45,
            18
          ],
          "text": "42.030266",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-20",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            400,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-20",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            450,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            450,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-20",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            400,
            234,
            45,
            18
          ],
          "text": "40",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-20",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            450,
            234,
            45,
            18
          ],
          "text": "41.002568",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-21",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            520,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-21",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            570,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            570,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-21",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            520,
            234,
            45,
            18
          ],
          "text": "43",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-21",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            570,
            234,
            45,
            18
          ],
          "text": "40",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-22",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            640,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-22",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            690,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            690,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-22",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            640,
            234,
            45,
            18
          ],
          "text": "26",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-22",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            690,
            234,
            45,
            18
          ],
          "text": "39.021946",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-23",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            760,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-23",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            810,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            810,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-23",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            760,
            234,
            45,
            18
          ],
          "text": "32",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-23",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            810,
            234,
            45,
            18
          ],
          "text": "38.067806",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-24",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            880,
            212,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            212,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-24",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            930,
            212,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            930,
            212,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-24",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            880,
            234,
            45,
            18
          ],
          "text": "38",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-24",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            930,
            234,
            45,
            18
          ],
          "text": "37.136997",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-25",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-25",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            90,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            90,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-25",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            304,
            45,
            18
          ],
          "text": "46",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-25",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            90,
            304,
            45,
            18
          ],
          "text": "36.228947",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-26",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            160,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-26",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            210,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            210,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-26",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            304,
            45,
            18
          ],
          "text": "22",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-26",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            210,
            304,
            45,
            18
          ],
          "text": "35.3431",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-27",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            280,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-27",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            330,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            330,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-27",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            280,
            304,
            45,
            18
          ],
          "text": "16",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-27",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            330,
            304,
            45,
            18
          ],
          "text": "34.478913",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-28",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            400,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-28",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            450,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            450,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-28",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            400,
            304,
            45,
            18
          ],
          "text": "4",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-28",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            450,
            304,
            45,
            18
          ],
          "text": "33.635857",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-29",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            520,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-29",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            570,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            570,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-29",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            520,
            304,
            45,
            18
          ],
          "text": "45",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-29",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            570,
            304,
            45,
            18
          ],
          "text": "32.813414",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-30",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            640,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-30",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            690,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            690,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-30",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            640,
            304,
            45,
            18
          ],
          "text": "23",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-30",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            690,
            304,
            45,
            18
          ],
          "text": "32.011082",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-31",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            760,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-31",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            810,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            810,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-31",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            760,
            304,
            45,
            18
          ],
          "text": "17",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-31",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            810,
            304,
            45,
            18
          ],
          "text": "31.228367",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-32",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            880,
            282,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            282,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-32",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            930,
            282,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            930,
            282,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-32",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            880,
            304,
            45,
            18
          ],
          "text": "5",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-32",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            930,
            304,
            45,
            18
          ],
          "text": "30.464791",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-33",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-33",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            90,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            90,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-33",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            374,
            45,
            18
          ],
          "text": "11",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-33",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            90,
            374,
            45,
            18
          ],
          "text": "29.72",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-34",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            160,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-34",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            210,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            210,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-34",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            374,
            45,
            18
          ],
          "text": "21",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-34",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            210,
            374,
            45,
            18
          ],
          "text": "28.993194",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-35",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            280,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-35",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            330,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            330,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-35",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            280,
            374,
            45,
            18
          ],
          "text": "15",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-35",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            330,
            374,
            45,
            18
          ],
          "text": "28.284271",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-36",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            400,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-36",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            450,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            450,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-36",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            400,
            374,
            45,
            18
          ],
          "text": "3",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-36",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            450,
            374,
            45,
            18
          ],
          "text": "27.592682",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-37",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            520,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-37",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            570,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            570,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-37",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            520,
            374,
            45,
            18
          ],
          "text": "9",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-37",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            570,
            374,
            45,
            18
          ],
          "text": "26.918004",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-38",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            640,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-38",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            690,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            690,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-38",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            640,
            374,
            45,
            18
          ],
          "text": "20",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-38",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            690,
            374,
            45,
            18
          ],
          "text": "26.26",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-39",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            760,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-39",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            810,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            810,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-39",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            760,
            374,
            45,
            18
          ],
          "text": "14",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-39",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            810,
            374,
            45,
            18
          ],
          "text": "25.617734",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-40",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            880,
            352,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            352,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-40",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            930,
            352,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            930,
            352,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-40",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            880,
            374,
            45,
            18
          ],
          "text": "2",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-40",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            930,
            374,
            45,
            18
          ],
          "text": "24.991345",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-41",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-41",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            90,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            90,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-41",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            444,
            45,
            18
          ],
          "text": "8",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-41",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            90,
            444,
            45,
            18
          ],
          "text": "24.380273",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-42",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            160,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            160,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-42",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            210,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            210,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-42",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            444,
            45,
            18
          ],
          "text": "19",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-42",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            210,
            444,
            45,
            18
          ],
          "text": "23.784142",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-43",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            280,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            280,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-43",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            330,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            330,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-43",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            280,
            444,
            45,
            18
          ],
          "text": "13",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-43",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            330,
            444,
            45,
            18
          ],
          "text": "23.202588",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-44",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            400,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            400,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-44",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            450,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            450,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-44",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            400,
            444,
            45,
            18
          ],
          "text": "1",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-44",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            450,
            444,
            45,
            18
          ],
          "text": "22.635253",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-45",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            520,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            520,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-45",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            570,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            570,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-45",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            520,
            444,
            45,
            18
          ],
          "text": "7",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-45",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            570,
            444,
            45,
            18
          ],
          "text": "22.08179",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-46",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            640,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            640,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-46",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            690,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            690,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-46",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            640,
            444,
            45,
            18
          ],
          "text": "18",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-46",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            690,
            444,
            45,
            18
          ],
          "text": "21.541861",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-47",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            760,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            760,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-47",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            810,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            810,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-47",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            760,
            444,
            45,
            18
          ],
          "text": "12",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-47",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            810,
            444,
            45,
            18
          ],
          "text": "21.015133",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-48",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            880,
            422,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            880,
            422,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-48",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            930,
            422,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            930,
            422,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-48",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            880,
            444,
            45,
            18
          ],
          "text": "0",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-48",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            930,
            444,
            45,
            18
          ],
          "text": "20.501284",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-vk-obj-49",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            492,
            48,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            492,
            48,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-hz-obj-49",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            90,
            492,
            60,
            20
          ],
          "presentation": 1,
          "presentation_rect": [
            90,
            492,
            60,
            20
          ]
        }
      },
      {
        "box": {
          "id": "edit-initvk-obj-49",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            514,
            45,
            18
          ],
          "text": "6",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-inithz-obj-49",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            90,
            514,
            45,
            18
          ],
          "text": "20",
          "presentation": 0
        }
      },
      {
        "box": {
          "id": "edit-load",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "bang"
          ],
          "patching_rect": [
            900,
            20,
            58,
            22
          ],
          "text": "loadbang"
        }
      },
      {
        "box": {
          "id": "edit-legend",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            40,
            560,
            18
          ],
          "presentation": 1,
          "presentation_rect": [
            40,
            40,
            560,
            18
          ],
          "text": "Gauche = POSITION · Droite = Hz (modifiables après build)"
        }
      }
    ],
    "lines": [
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-10",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-11",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-12",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-13",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-14",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-15",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-16",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-17",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-18",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-19",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-20",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-21",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-22",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-23",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-24",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-25",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-26",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-27",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-28",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-29",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-30",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-31",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-32",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-33",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-34",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-35",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-36",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-37",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-38",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-39",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-10",
            0
          ],
          "order": 34,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-11",
            0
          ],
          "order": 29,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-12",
            0
          ],
          "order": 24,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-13",
            0
          ],
          "order": 19,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-14",
            0
          ],
          "order": 14,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-15",
            0
          ],
          "order": 9,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-16",
            0
          ],
          "order": 4,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-17",
            0
          ],
          "order": 39,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-18",
            0
          ],
          "order": 33,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-19",
            0
          ],
          "order": 28,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-20",
            0
          ],
          "order": 23,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-21",
            0
          ],
          "order": 18,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-22",
            0
          ],
          "order": 13,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-23",
            0
          ],
          "order": 8,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-24",
            0
          ],
          "order": 3,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-25",
            0
          ],
          "order": 38,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-26",
            0
          ],
          "order": 32,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-27",
            0
          ],
          "order": 27,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-28",
            0
          ],
          "order": 22,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-29",
            0
          ],
          "order": 17,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-30",
            0
          ],
          "order": 12,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-31",
            0
          ],
          "order": 7,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-32",
            0
          ],
          "order": 2,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-33",
            0
          ],
          "order": 37,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-34",
            0
          ],
          "order": 31,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-35",
            0
          ],
          "order": 26,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-36",
            0
          ],
          "order": 21,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-37",
            0
          ],
          "order": 16,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-38",
            0
          ],
          "order": 11,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-39",
            0
          ],
          "order": 6,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-40",
            0
          ],
          "order": 1,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-41",
            0
          ],
          "order": 36,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-42",
            0
          ],
          "order": 30,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-43",
            0
          ],
          "order": 25,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-44",
            0
          ],
          "order": 20,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-45",
            0
          ],
          "order": 15,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-46",
            0
          ],
          "order": 10,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-47",
            0
          ],
          "order": 5,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-48",
            0
          ],
          "order": 0,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-49",
            0
          ],
          "order": 35,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-9",
            0
          ],
          "order": 40,
          "source": [
            "obj-4",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-40",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-41",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-42",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-43",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-44",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-45",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-46",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-47",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-48",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-49",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-53",
            0
          ],
          "source": [
            "obj-51",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-51",
            0
          ],
          "source": [
            "obj-52",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-7",
            1
          ],
          "order": 1,
          "source": [
            "obj-53",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-7",
            0
          ],
          "order": 2,
          "source": [
            "obj-53",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-8",
            0
          ],
          "order": 0,
          "source": [
            "obj-53",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-52",
            0
          ],
          "source": [
            "obj-6",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "obj-6",
            0
          ],
          "source": [
            "obj-9",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "probe-set",
            0
          ],
          "source": [
            "probe-js",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "probe-js",
            0
          ],
          "order": 0,
          "source": [
            "probe-key",
            1
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "probe-n0",
            0
          ],
          "source": [
            "probe-key",
            0
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "probe-n1",
            0
          ],
          "order": 1,
          "source": [
            "probe-key",
            1
          ]
        }
      },
      {
        "patchline": {
          "destination": [
            "probe-sym",
            0
          ],
          "source": [
            "probe-set",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-9",
            0
          ],
          "destination": [
            "obj-9",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-9",
            0
          ],
          "destination": [
            "obj-9",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-10",
            0
          ],
          "destination": [
            "obj-10",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-10",
            0
          ],
          "destination": [
            "obj-10",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-11",
            0
          ],
          "destination": [
            "obj-11",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-11",
            0
          ],
          "destination": [
            "obj-11",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-12",
            0
          ],
          "destination": [
            "obj-12",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-12",
            0
          ],
          "destination": [
            "obj-12",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-13",
            0
          ],
          "destination": [
            "obj-13",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-13",
            0
          ],
          "destination": [
            "obj-13",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-14",
            0
          ],
          "destination": [
            "obj-14",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-14",
            0
          ],
          "destination": [
            "obj-14",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-15",
            0
          ],
          "destination": [
            "obj-15",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-15",
            0
          ],
          "destination": [
            "obj-15",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-16",
            0
          ],
          "destination": [
            "obj-16",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-16",
            0
          ],
          "destination": [
            "obj-16",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-17",
            0
          ],
          "destination": [
            "obj-17",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-17",
            0
          ],
          "destination": [
            "obj-17",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-18",
            0
          ],
          "destination": [
            "obj-18",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-18",
            0
          ],
          "destination": [
            "obj-18",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-19",
            0
          ],
          "destination": [
            "obj-19",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-19",
            0
          ],
          "destination": [
            "obj-19",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-20",
            0
          ],
          "destination": [
            "obj-20",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-20",
            0
          ],
          "destination": [
            "obj-20",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-21",
            0
          ],
          "destination": [
            "obj-21",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-21",
            0
          ],
          "destination": [
            "obj-21",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-22",
            0
          ],
          "destination": [
            "obj-22",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-22",
            0
          ],
          "destination": [
            "obj-22",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-23",
            0
          ],
          "destination": [
            "obj-23",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-23",
            0
          ],
          "destination": [
            "obj-23",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-24",
            0
          ],
          "destination": [
            "obj-24",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-24",
            0
          ],
          "destination": [
            "obj-24",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-25",
            0
          ],
          "destination": [
            "obj-25",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-25",
            0
          ],
          "destination": [
            "obj-25",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-26",
            0
          ],
          "destination": [
            "obj-26",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-26",
            0
          ],
          "destination": [
            "obj-26",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-27",
            0
          ],
          "destination": [
            "obj-27",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-27",
            0
          ],
          "destination": [
            "obj-27",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-28",
            0
          ],
          "destination": [
            "obj-28",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-28",
            0
          ],
          "destination": [
            "obj-28",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-29",
            0
          ],
          "destination": [
            "obj-29",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-29",
            0
          ],
          "destination": [
            "obj-29",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-30",
            0
          ],
          "destination": [
            "obj-30",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-30",
            0
          ],
          "destination": [
            "obj-30",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-31",
            0
          ],
          "destination": [
            "obj-31",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-31",
            0
          ],
          "destination": [
            "obj-31",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-32",
            0
          ],
          "destination": [
            "obj-32",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-32",
            0
          ],
          "destination": [
            "obj-32",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-33",
            0
          ],
          "destination": [
            "obj-33",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-33",
            0
          ],
          "destination": [
            "obj-33",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-34",
            0
          ],
          "destination": [
            "obj-34",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-34",
            0
          ],
          "destination": [
            "obj-34",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-35",
            0
          ],
          "destination": [
            "obj-35",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-35",
            0
          ],
          "destination": [
            "obj-35",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-36",
            0
          ],
          "destination": [
            "obj-36",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-36",
            0
          ],
          "destination": [
            "obj-36",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-37",
            0
          ],
          "destination": [
            "obj-37",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-37",
            0
          ],
          "destination": [
            "obj-37",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-38",
            0
          ],
          "destination": [
            "obj-38",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-38",
            0
          ],
          "destination": [
            "obj-38",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-39",
            0
          ],
          "destination": [
            "obj-39",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-39",
            0
          ],
          "destination": [
            "obj-39",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-40",
            0
          ],
          "destination": [
            "obj-40",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-40",
            0
          ],
          "destination": [
            "obj-40",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-41",
            0
          ],
          "destination": [
            "obj-41",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-41",
            0
          ],
          "destination": [
            "obj-41",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-42",
            0
          ],
          "destination": [
            "obj-42",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-42",
            0
          ],
          "destination": [
            "obj-42",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-43",
            0
          ],
          "destination": [
            "obj-43",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-43",
            0
          ],
          "destination": [
            "obj-43",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-44",
            0
          ],
          "destination": [
            "obj-44",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-44",
            0
          ],
          "destination": [
            "obj-44",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-45",
            0
          ],
          "destination": [
            "obj-45",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-45",
            0
          ],
          "destination": [
            "obj-45",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-46",
            0
          ],
          "destination": [
            "obj-46",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-46",
            0
          ],
          "destination": [
            "obj-46",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-47",
            0
          ],
          "destination": [
            "obj-47",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-47",
            0
          ],
          "destination": [
            "obj-47",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-48",
            0
          ],
          "destination": [
            "obj-48",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-48",
            0
          ],
          "destination": [
            "obj-48",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz-obj-49",
            0
          ],
          "destination": [
            "obj-49",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk-obj-49",
            0
          ],
          "destination": [
            "obj-49",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-9",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-9",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-9",
            0
          ],
          "destination": [
            "edit-vk-obj-9",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-9",
            0
          ],
          "destination": [
            "edit-hz-obj-9",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-10",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-10",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-10",
            0
          ],
          "destination": [
            "edit-vk-obj-10",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-10",
            0
          ],
          "destination": [
            "edit-hz-obj-10",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-11",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-11",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-11",
            0
          ],
          "destination": [
            "edit-vk-obj-11",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-11",
            0
          ],
          "destination": [
            "edit-hz-obj-11",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-12",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-12",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-12",
            0
          ],
          "destination": [
            "edit-vk-obj-12",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-12",
            0
          ],
          "destination": [
            "edit-hz-obj-12",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-13",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-13",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-13",
            0
          ],
          "destination": [
            "edit-vk-obj-13",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-13",
            0
          ],
          "destination": [
            "edit-hz-obj-13",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-14",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-14",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-14",
            0
          ],
          "destination": [
            "edit-vk-obj-14",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-14",
            0
          ],
          "destination": [
            "edit-hz-obj-14",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-15",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-15",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-15",
            0
          ],
          "destination": [
            "edit-vk-obj-15",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-15",
            0
          ],
          "destination": [
            "edit-hz-obj-15",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-16",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-16",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-16",
            0
          ],
          "destination": [
            "edit-vk-obj-16",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-16",
            0
          ],
          "destination": [
            "edit-hz-obj-16",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-17",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-17",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-17",
            0
          ],
          "destination": [
            "edit-vk-obj-17",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-17",
            0
          ],
          "destination": [
            "edit-hz-obj-17",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-18",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-18",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-18",
            0
          ],
          "destination": [
            "edit-vk-obj-18",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-18",
            0
          ],
          "destination": [
            "edit-hz-obj-18",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-19",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-19",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-19",
            0
          ],
          "destination": [
            "edit-vk-obj-19",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-19",
            0
          ],
          "destination": [
            "edit-hz-obj-19",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-20",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-20",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-20",
            0
          ],
          "destination": [
            "edit-vk-obj-20",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-20",
            0
          ],
          "destination": [
            "edit-hz-obj-20",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-21",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-21",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-21",
            0
          ],
          "destination": [
            "edit-vk-obj-21",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-21",
            0
          ],
          "destination": [
            "edit-hz-obj-21",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-22",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-22",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-22",
            0
          ],
          "destination": [
            "edit-vk-obj-22",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-22",
            0
          ],
          "destination": [
            "edit-hz-obj-22",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-23",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-23",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-23",
            0
          ],
          "destination": [
            "edit-vk-obj-23",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-23",
            0
          ],
          "destination": [
            "edit-hz-obj-23",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-24",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-24",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-24",
            0
          ],
          "destination": [
            "edit-vk-obj-24",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-24",
            0
          ],
          "destination": [
            "edit-hz-obj-24",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-25",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-25",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-25",
            0
          ],
          "destination": [
            "edit-vk-obj-25",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-25",
            0
          ],
          "destination": [
            "edit-hz-obj-25",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-26",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-26",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-26",
            0
          ],
          "destination": [
            "edit-vk-obj-26",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-26",
            0
          ],
          "destination": [
            "edit-hz-obj-26",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-27",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-27",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-27",
            0
          ],
          "destination": [
            "edit-vk-obj-27",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-27",
            0
          ],
          "destination": [
            "edit-hz-obj-27",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-28",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-28",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-28",
            0
          ],
          "destination": [
            "edit-vk-obj-28",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-28",
            0
          ],
          "destination": [
            "edit-hz-obj-28",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-29",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-29",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-29",
            0
          ],
          "destination": [
            "edit-vk-obj-29",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-29",
            0
          ],
          "destination": [
            "edit-hz-obj-29",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-30",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-30",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-30",
            0
          ],
          "destination": [
            "edit-vk-obj-30",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-30",
            0
          ],
          "destination": [
            "edit-hz-obj-30",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-31",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-31",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-31",
            0
          ],
          "destination": [
            "edit-vk-obj-31",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-31",
            0
          ],
          "destination": [
            "edit-hz-obj-31",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-32",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-32",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-32",
            0
          ],
          "destination": [
            "edit-vk-obj-32",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-32",
            0
          ],
          "destination": [
            "edit-hz-obj-32",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-33",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-33",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-33",
            0
          ],
          "destination": [
            "edit-vk-obj-33",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-33",
            0
          ],
          "destination": [
            "edit-hz-obj-33",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-34",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-34",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-34",
            0
          ],
          "destination": [
            "edit-vk-obj-34",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-34",
            0
          ],
          "destination": [
            "edit-hz-obj-34",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-35",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-35",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-35",
            0
          ],
          "destination": [
            "edit-vk-obj-35",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-35",
            0
          ],
          "destination": [
            "edit-hz-obj-35",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-36",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-36",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-36",
            0
          ],
          "destination": [
            "edit-vk-obj-36",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-36",
            0
          ],
          "destination": [
            "edit-hz-obj-36",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-37",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-37",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-37",
            0
          ],
          "destination": [
            "edit-vk-obj-37",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-37",
            0
          ],
          "destination": [
            "edit-hz-obj-37",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-38",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-38",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-38",
            0
          ],
          "destination": [
            "edit-vk-obj-38",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-38",
            0
          ],
          "destination": [
            "edit-hz-obj-38",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-39",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-39",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-39",
            0
          ],
          "destination": [
            "edit-vk-obj-39",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-39",
            0
          ],
          "destination": [
            "edit-hz-obj-39",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-40",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-40",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-40",
            0
          ],
          "destination": [
            "edit-vk-obj-40",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-40",
            0
          ],
          "destination": [
            "edit-hz-obj-40",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-41",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-41",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-41",
            0
          ],
          "destination": [
            "edit-vk-obj-41",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-41",
            0
          ],
          "destination": [
            "edit-hz-obj-41",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-42",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-42",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-42",
            0
          ],
          "destination": [
            "edit-vk-obj-42",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-42",
            0
          ],
          "destination": [
            "edit-hz-obj-42",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-43",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-43",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-43",
            0
          ],
          "destination": [
            "edit-vk-obj-43",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-43",
            0
          ],
          "destination": [
            "edit-hz-obj-43",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-44",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-44",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-44",
            0
          ],
          "destination": [
            "edit-vk-obj-44",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-44",
            0
          ],
          "destination": [
            "edit-hz-obj-44",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-45",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-45",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-45",
            0
          ],
          "destination": [
            "edit-vk-obj-45",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-45",
            0
          ],
          "destination": [
            "edit-hz-obj-45",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-46",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-46",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-46",
            0
          ],
          "destination": [
            "edit-vk-obj-46",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-46",
            0
          ],
          "destination": [
            "edit-hz-obj-46",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-47",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-47",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-47",
            0
          ],
          "destination": [
            "edit-vk-obj-47",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-47",
            0
          ],
          "destination": [
            "edit-hz-obj-47",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-48",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-48",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-48",
            0
          ],
          "destination": [
            "edit-vk-obj-48",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-48",
            0
          ],
          "destination": [
            "edit-hz-obj-48",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-initvk-obj-49",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-load",
            0
          ],
          "destination": [
            "edit-inithz-obj-49",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-initvk-obj-49",
            0
          ],
          "destination": [
            "edit-vk-obj-49",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-inithz-obj-49",
            0
          ],
          "destination": [
            "edit-hz-obj-49",
            0
          ]
        }
      }
    ],
    "parameters": {
      "obj-6": [
        "live.gain~[1]",
        "live.gain~[1]",
        0
      ],
      "parameterbanks": {
        "0": {
          "index": 0,
          "name": "",
          "parameters": [
            "-",
            "-",
            "-",
            "-",
            "-",
            "-",
            "-",
            "-"
          ],
          "buttons": [
            "-",
            "-",
            "-",
            "-",
            "-",
            "-",
            "-",
            "-"
          ]
        }
      },
      "inherited_shortname": 1
    },
    "autosave": 0,
    "openinpresentation": 1
  }
}

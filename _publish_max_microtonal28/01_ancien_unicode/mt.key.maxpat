{
  "patcher": {
    "fileversion": 1,
    "appversion": {
      "major": 9,
      "minor": 0,
      "revision": 4,
      "architecture": "x64",
      "modernui": 1
    },
    "classnamespace": "box",
    "rect": [
      80,
      80,
      720,
      480
    ],
    "bglocked": 0,
    "bgmode": 0,
    "boxes": [
      {
        "box": {
          "id": "obj-in",
          "maxclass": "inlet",
          "numinlets": 0,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            20,
            30,
            30
          ]
        }
      },
      {
        "box": {
          "id": "obj-load",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "bang"
          ],
          "patching_rect": [
            120,
            20,
            58,
            22
          ],
          "text": "loadbang"
        }
      },
      {
        "box": {
          "id": "obj-freq",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            70,
            50,
            22
          ],
          "text": "#2"
        }
      },
      {
        "box": {
          "id": "obj-base",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            110,
            60,
            22
          ]
        }
      },
      {
        "box": {
          "id": "obj-recv",
          "maxclass": "newobj",
          "numinlets": 0,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            110,
            56,
            22
          ],
          "text": "r mt_oct"
        }
      },
      {
        "box": {
          "id": "obj-trig",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "bang",
            ""
          ],
          "patching_rect": [
            160,
            140,
            40,
            22
          ],
          "text": "t b f"
        }
      },
      {
        "box": {
          "id": "obj-oct",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            200,
            170,
            60,
            22
          ]
        }
      },
      {
        "box": {
          "id": "obj-mul",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            190,
            36,
            22
          ],
          "text": "* 1."
        }
      },
      {
        "box": {
          "id": "obj-hz",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            40,
            230,
            60,
            22
          ]
        }
      },
      {
        "box": {
          "id": "obj-cycle",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            270,
            48,
            22
          ],
          "text": "cycle~"
        }
      },
      {
        "box": {
          "id": "obj-atk",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            280,
            140,
            55,
            22
          ],
          "text": "0.18 40"
        }
      },
      {
        "box": {
          "id": "obj-rel",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            400,
            140,
            50,
            22
          ],
          "text": "0. 80"
        }
      },
      {
        "box": {
          "id": "obj-line",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            280,
            180,
            40,
            22
          ],
          "text": "line~"
        }
      },
      {
        "box": {
          "id": "obj-vca",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            320,
            32,
            22
          ],
          "text": "*~"
        }
      },
      {
        "box": {
          "id": "obj-out",
          "maxclass": "outlet",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            370,
            30,
            30
          ]
        }
      },
      {
        "box": {
          "id": "obj-key",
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
            280,
            20,
            50.5,
            22
          ],
          "text": "key"
        }
      },
      {
        "box": {
          "id": "obj-keyup",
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
            400,
            20,
            50.5,
            22
          ],
          "text": "keyup"
        }
      },
      {
        "box": {
          "id": "obj-n1",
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
            55,
            50,
            22
          ]
        }
      },
      {
        "box": {
          "id": "obj-n2",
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
            55,
            50,
            22
          ]
        }
      },
      {
        "box": {
          "id": "obj-sel1",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 2,
          "outlettype": [
            "bang",
            ""
          ],
          "patching_rect": [
            280,
            95,
            61,
            22
          ],
          "text": "select #1"
        }
      },
      {
        "box": {
          "id": "obj-sel2",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 2,
          "outlettype": [
            "bang",
            ""
          ],
          "patching_rect": [
            400,
            95,
            61,
            22
          ],
          "text": "select #1"
        }
      },
      {
        "box": {
          "id": "obj-c1",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            280,
            220,
            280,
            40
          ],
          "text": "linear attack 40ms / release 80ms; amp 0.18 for poly headroom"
        }
      }
    ],
    "lines": [
      {
        "patchline": {
          "source": [
            "obj-in",
            0
          ],
          "destination": [
            "obj-freq",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-load",
            0
          ],
          "destination": [
            "obj-freq",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-freq",
            0
          ],
          "destination": [
            "obj-base",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-base",
            0
          ],
          "destination": [
            "obj-mul",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-recv",
            0
          ],
          "destination": [
            "obj-trig",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-trig",
            1
          ],
          "destination": [
            "obj-oct",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-trig",
            1
          ],
          "destination": [
            "obj-mul",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-trig",
            0
          ],
          "destination": [
            "obj-base",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-mul",
            0
          ],
          "destination": [
            "obj-hz",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-hz",
            0
          ],
          "destination": [
            "obj-cycle",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-cycle",
            0
          ],
          "destination": [
            "obj-vca",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-line",
            0
          ],
          "destination": [
            "obj-vca",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-vca",
            0
          ],
          "destination": [
            "obj-out",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-key",
            3
          ],
          "destination": [
            "obj-n1",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-keyup",
            3
          ],
          "destination": [
            "obj-n2",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-n1",
            0
          ],
          "destination": [
            "obj-sel1",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-n2",
            0
          ],
          "destination": [
            "obj-sel2",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-sel1",
            0
          ],
          "destination": [
            "obj-atk",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-sel1",
            0
          ],
          "destination": [
            "obj-hz",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-atk",
            0
          ],
          "destination": [
            "obj-line",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-sel2",
            0
          ],
          "destination": [
            "obj-rel",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "obj-rel",
            0
          ],
          "destination": [
            "obj-line",
            0
          ]
        }
      }
    ],
    "dependency_cache": [],
    "autosave": 0,
    "title": "mt.key"
  }
}
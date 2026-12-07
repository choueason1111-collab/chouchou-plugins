{
  "patcher": {
    "fileversion": 1,
    "appversion": {
      "major": 9,
      "minor": 1,
      "revision": 4,
      "architecture": "x64",
      "modernui": 1
    },
    "classnamespace": "box",
    "rect": [
      80.0,
      80.0,
      900.0,
      900.0
    ],
    "title": "test codes clavier — 28E stable",
    "boxes": [
      {
        "box": {
          "id": "c-title",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            20,
            700,
            20
          ],
          "text": "ZONE DE TEST — codes clavier (macOS) | Disposition AZERTY conservée"
        }
      },
      {
        "box": {
          "id": "c-how1",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            44,
            780,
            20
          ],
          "text": "1. Cliquez la fenêtre pour la focus. 2. Appuyez une touche. 3. Lisez les 4 nombres. 4. Utilisez surtout le CODE POSITION."
        }
      },
      {
        "box": {
          "id": "c-how2",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            66,
            780,
            20
          ],
          "text": "Si une note manque dans le clavier stable : copiez « code position » dans mt.key.stable CODE frequence  (remplacez CODE)."
        }
      },
      {
        "box": {
          "id": "c-how3",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            88,
            780,
            20
          ],
          "text": "Vous pouvez aussi éditer table_mac_vk_editable.txt puis reporter les chiffres. Les boîtes jaunes ci-dessous sont modifiables."
        }
      },
      {
        "box": {
          "id": "key",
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
            40,
            130,
            40,
            22
          ],
          "text": "key"
        }
      },
      {
        "box": {
          "id": "keyup",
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
            130,
            50,
            22
          ],
          "text": "keyup"
        }
      },
      {
        "box": {
          "id": "c-u",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            158,
            110,
            36
          ],
          "text": "1. Unicode (caractère) — fragile"
        }
      },
      {
        "box": {
          "id": "c-p",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            130,
            158,
            140,
            36
          ],
          "text": "2. CODE POSITION (macOS) — à utiliser"
        }
      },
      {
        "box": {
          "id": "c-m",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            250,
            158,
            110,
            36
          ],
          "text": "3. Modificateurs"
        }
      },
      {
        "box": {
          "id": "c-i",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            340,
            158,
            110,
            36
          ],
          "text": "4. Code indépendant plateforme"
        }
      },
      {
        "box": {
          "id": "n0",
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
            200,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "n1",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            150,
            200,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "n2",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            270,
            200,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "n3",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            360,
            200,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "c-down",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            450,
            200,
            80,
            20
          ],
          "text": "↓ enfoncée"
        }
      },
      {
        "box": {
          "id": "u0",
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
            230,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "u1",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            150,
            230,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "u2",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            270,
            230,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "u3",
          "maxclass": "number",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            360,
            230,
            70,
            22
          ]
        }
      },
      {
        "box": {
          "id": "c-up",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            450,
            230,
            80,
            20
          ],
          "text": "↑ relâchée"
        }
      },
      {
        "box": {
          "id": "c-edit",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            280,
            520,
            20
          ],
          "text": "ÉDITION MANUELLE — essayez un code position + une fréquence, puis bang pour entendre :"
        }
      },
      {
        "box": {
          "id": "lbl-vk",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            310,
            100,
            20
          ],
          "text": "code position"
        }
      },
      {
        "box": {
          "id": "edit-vk",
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
            332,
            70,
            22
          ],
          "bgcolor": [
            1.0,
            0.95,
            0.6,
            1.0
          ]
        }
      },
      {
        "box": {
          "id": "lbl-hz",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            130,
            310,
            80,
            20
          ],
          "text": "fréquence Hz"
        }
      },
      {
        "box": {
          "id": "edit-hz",
          "maxclass": "flonum",
          "numinlets": 1,
          "numoutlets": 2,
          "outlettype": [
            "",
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            130,
            332,
            80,
            22
          ],
          "bgcolor": [
            1.0,
            0.95,
            0.6,
            1.0
          ]
        }
      },
      {
        "box": {
          "id": "btn-test",
          "maxclass": "button",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "bang"
          ],
          "parameter_enable": 0,
          "patching_rect": [
            230,
            330,
            24,
            24
          ]
        }
      },
      {
        "box": {
          "id": "c-bang",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            260,
            332,
            200,
            20
          ],
          "text": "bang = jouer 300 ms (test)"
        }
      },
      {
        "box": {
          "id": "load",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "bang"
          ],
          "patching_rect": [
            480,
            310,
            58,
            22
          ],
          "text": "loadbang"
        }
      },
      {
        "box": {
          "id": "msg-vk0",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            480,
            340,
            40,
            22
          ],
          "text": "6"
        }
      },
      {
        "box": {
          "id": "msg-hz0",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            530,
            340,
            50,
            22
          ],
          "text": "20."
        }
      },
      {
        "box": {
          "id": "c-coll",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            380,
            600,
            20
          ],
          "text": "Table chargée (coll) : code position → step symbole Hz. Double-cliquez [coll] pour éditer / sauver."
        }
      },
      {
        "box": {
          "id": "coll",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 4,
          "outlettype": [
            "",
            "",
            "",
            ""
          ],
          "patching_rect": [
            40,
            408,
            160,
            22
          ],
          "text": "coll coll_mac_vk.txt"
        }
      },
      {
        "box": {
          "id": "msg-read",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            220,
            408,
            70,
            22
          ],
          "text": "read coll_mac_vk.txt"
        }
      },
      {
        "box": {
          "id": "load2",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "bang"
          ],
          "patching_rect": [
            310,
            408,
            58,
            22
          ],
          "text": "loadbang"
        }
      },
      {
        "box": {
          "id": "look",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            150,
            440,
            90,
            22
          ],
          "text": "$1"
        }
      },
      {
        "box": {
          "id": "found",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            40,
            480,
            200,
            22
          ],
          "text": "trouvé : step $1  $2  $3 Hz"
        }
      },
      {
        "box": {
          "id": "notfound",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            260,
            480,
            220,
            22
          ],
          "text": "pas dans la table — ajoutez ce code"
        }
      },
      {
        "box": {
          "id": "c-result",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            510,
            500,
            20
          ],
          "text": "Résultat de la table pour la dernière touche :"
        }
      },
      {
        "box": {
          "id": "result",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            532,
            500,
            20
          ],
          "text": "(appuyez une touche)"
        }
      },
      {
        "box": {
          "id": "unp",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 3,
          "outlettype": [
            "",
            "",
            ""
          ],
          "patching_rect": [
            400,
            440,
            90,
            22
          ],
          "text": "unpack i s f"
        }
      },
      {
        "box": {
          "id": "c-audio",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            580,
            400,
            20
          ],
          "text": "Audio de test (écoutez si le code position + Hz sont bons) :"
        }
      },
      {
        "box": {
          "id": "cycle",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            610,
            48,
            22
          ],
          "text": "cycle~"
        }
      },
      {
        "box": {
          "id": "line",
          "maxclass": "newobj",
          "numinlets": 1,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            160,
            610,
            40,
            22
          ],
          "text": "line~"
        }
      },
      {
        "box": {
          "id": "mul",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            "signal"
          ],
          "patching_rect": [
            40,
            650,
            32,
            22
          ],
          "text": "*~"
        }
      },
      {
        "box": {
          "id": "dac",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 0,
          "patching_rect": [
            40,
            690,
            45,
            22
          ],
          "text": "ezdac~"
        }
      },
      {
        "box": {
          "id": "atk",
          "maxclass": "message",
          "numinlets": 2,
          "numoutlets": 1,
          "outlettype": [
            ""
          ],
          "patching_rect": [
            160,
            580,
            70,
            22
          ],
          "text": "0.2 10, 0.2 280 10 0."
        }
      },
      {
        "box": {
          "id": "sel-live",
          "maxclass": "newobj",
          "numinlets": 2,
          "numoutlets": 2,
          "outlettype": [
            "bang",
            ""
          ],
          "patching_rect": [
            280,
            610,
            55,
            22
          ],
          "text": "select"
        }
      },
      {
        "box": {
          "id": "c-live",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            350,
            610,
            320,
            20
          ],
          "text": "joue aussi quand la touche enfoncée = code position édité"
        }
      },
      {
        "box": {
          "id": "c-ref0",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            730,
            700,
            20
          ],
          "text": "Référence mac_vk (modifiable) :"
        }
      },
      {
        "box": {
          "id": "c-ref1",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            752,
            780,
            18
          ],
          "text": "w=6  q=0  a=12  &=18  x=7  s=1  z=13  É=19"
        }
      },
      {
        "box": {
          "id": "c-ref2",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            770,
            780,
            18
          ],
          "text": "c=8  d=2  e=14  \"=20  v=9  f=3  r=15  '=21"
        }
      },
      {
        "box": {
          "id": "c-ref3",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            788,
            780,
            18
          ],
          "text": "b=11  g=5  t=17  (=23  n=45  h=4  y=16  §=22"
        }
      },
      {
        "box": {
          "id": "c-ref4",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            806,
            780,
            18
          ],
          "text": ",=46  j=38  u=32  È=26  ;=43  k=40  i=34  !=28"
        }
      },
      {
        "box": {
          "id": "c-ref5",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            824,
            780,
            18
          ],
          "text": ":=47  l=37  o=31  Ç=25  ==44  m=41  p=35  À=29"
        }
      },
      {
        "box": {
          "id": "c-ref6",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            842,
            780,
            18
          ],
          "text": "Ù=39"
        }
      },
      {
        "box": {
          "id": "c-foot",
          "maxclass": "comment",
          "numinlets": 1,
          "numoutlets": 0,
          "patching_rect": [
            40,
            890,
            760,
            40
          ],
          "text": "Astuce : après correction, ouvrez clavier de microtonal 1.3 28E.stable.maxpat et changez l'argument de mt.key.stable. Gardez 01_ancien_unicode intact."
        }
      }
    ],
    "lines": [
      {
        "patchline": {
          "source": [
            "key",
            0
          ],
          "destination": [
            "n0",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "key",
            1
          ],
          "destination": [
            "n1",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "key",
            2
          ],
          "destination": [
            "n2",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "key",
            3
          ],
          "destination": [
            "n3",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "keyup",
            0
          ],
          "destination": [
            "u0",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "keyup",
            1
          ],
          "destination": [
            "u1",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "keyup",
            2
          ],
          "destination": [
            "u2",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "keyup",
            3
          ],
          "destination": [
            "u3",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "load",
            0
          ],
          "destination": [
            "msg-vk0",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "load",
            0
          ],
          "destination": [
            "msg-hz0",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "msg-vk0",
            0
          ],
          "destination": [
            "edit-vk",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "msg-hz0",
            0
          ],
          "destination": [
            "edit-hz",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "n1",
            0
          ],
          "destination": [
            "edit-vk",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "load2",
            0
          ],
          "destination": [
            "msg-read",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "msg-read",
            0
          ],
          "destination": [
            "coll",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "n1",
            0
          ],
          "destination": [
            "coll",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "coll",
            0
          ],
          "destination": [
            "found",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "found",
            0
          ],
          "destination": [
            "result",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "coll",
            0
          ],
          "destination": [
            "unp",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "unp",
            2
          ],
          "destination": [
            "edit-hz",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-hz",
            0
          ],
          "destination": [
            "cycle",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "btn-test",
            0
          ],
          "destination": [
            "atk",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "atk",
            0
          ],
          "destination": [
            "line",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "cycle",
            0
          ],
          "destination": [
            "mul",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "line",
            0
          ],
          "destination": [
            "mul",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "mul",
            0
          ],
          "destination": [
            "dac",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "mul",
            0
          ],
          "destination": [
            "dac",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "edit-vk",
            0
          ],
          "destination": [
            "sel-live",
            1
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "n1",
            0
          ],
          "destination": [
            "sel-live",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "sel-live",
            0
          ],
          "destination": [
            "atk",
            0
          ]
        }
      },
      {
        "patchline": {
          "source": [
            "sel-live",
            0
          ],
          "destination": [
            "edit-hz",
            0
          ]
        }
      }
    ],
    "dependency_cache": [],
    "autosave": 0
  }
}

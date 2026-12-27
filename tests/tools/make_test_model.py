#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""A small animated glTF model for the mod tool tests.

    make_test_model.py <out.gltf> <root name> <part name> <raise>
"""

import base64, json, struct, sys
path, root, part, up = sys.argv[1], sys.argv[2], sys.argv[3], float(sys.argv[4])
pos = struct.pack("<12f", 0,0,0, 4,0,0, 4,6,0, 0,6,1)
idx = struct.pack("<6H", 0,1,2, 0,2,3)
times = struct.pack("<4f", 0, 1/30, 2/30, 3/30)
move = struct.pack("<12f", *[v for f in range(4) for v in (f, 5 + up, 0)])
data = pos + idx + times + move
views, at = [], 0
for b in (pos, idx, times, move):
    views.append({"buffer": 0, "byteOffset": at, "byteLength": len(b)}); at += len(b)
json.dump({"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
  "nodes": [{"name": root, "children": [1]}, {"name": part, "mesh": 0, "translation": [0, 5, 0]}],
  "meshes": [{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1}]}],
  "animations": [{"name": "move", "channels": [{"sampler": 0, "target": {"node": 1, "path": "translation"}}],
                  "samplers": [{"input": 2, "output": 3}]}],
  "buffers": [{"byteLength": len(data), "uri": "data:application/octet-stream;base64," + base64.b64encode(data).decode()}],
  "bufferViews": views,
  "accessors": [{"bufferView": 0, "componentType": 5126, "count": 4, "type": "VEC3"},
                {"bufferView": 1, "componentType": 5123, "count": 6, "type": "SCALAR"},
                {"bufferView": 2, "componentType": 5126, "count": 4, "type": "SCALAR"},
                {"bufferView": 3, "componentType": 5126, "count": 4, "type": "VEC3"}]}, open(path, "w"))

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Converts the immediate mode models of the GLUT atlantis demo into FishMeshData.cpp.

usage: convert_models.py <atlantis source directory> <output .cpp>

- glBegin(GL_POLYGON) blocks become indexed triangles. The order is kept: seen from outside the
  models are counter-clockwise, as the engine expects. (The demo sets glFrontFace(GL_CW), which
  culls the outside and shows the inside of the far half instead.)
- Assignments such as "P012[1] = iP012[1] + seg5 * 1.5;" in the Draw functions become the vertex
  attribute deform = (x channel, x weight, y channel, y weight), applied by atlantis.vert.
"""
import re
import sys
from pathlib import Path

CHANNELS = {f"seg{i}": i for i in range(8)} | {"segup": 8, "chomp": 9}

NUMBER = r"[-+]?\d*\.?\d+(?:[eE][-+]?\d+)?"
VECTOR_RE = re.compile(
    rf"static float (i?[PN]\d+)\[3\]\s*=\s*\{{\s*({NUMBER})\s*,\s*({NUMBER})\s*,\s*({NUMBER})\s*\}};")
FUNCTION_RE = re.compile(r"^void\n(\w+)\([^)]*\)\n\{\n(.*?)^\}", re.M | re.S)
DEFORM_RE = re.compile(
    rf"(P\d+)\[([012])\]\s*=\s*i(P\d+)\[([012])\]\s*\+\s*(\w+)(?:\s*\*\s*({NUMBER}))?;")
STATEMENT_RE = re.compile(r"(\w+)\(([^;]*)\);")


def fail(message):
    sys.exit(f"error: {message}")


class Model:
    def __init__(self, path, draw_function):
        text = path.read_text(encoding="latin-1")
        self.name = path.stem
        self.vectors = {m[1]: tuple(map(float, m.group(2, 3, 4))) for m in VECTOR_RE.finditer(text)}
        self.functions = {m[1]: m[2] for m in FUNCTION_RE.finditer(text)}
        self.deforms = {}
        self.vertices = []
        self.indices = []
        self.polygon_count = 0
        self._lookup = {}
        self._normal = None
        self._polygon = None

        draw = self.functions[draw_function]
        self._read_deforms(draw)
        # The shark sorts its parts for the view direction with Fish_1 to Fish_8. The depth buffer
        # makes that unnecessary, as long as they all draw the same parts.
        sorted_parts = [f for f in self.functions if re.fullmatch(r"Fish_\d", f)]
        if sorted_parts:
            parts = [sorted(self._calls(self.functions[f])) for f in sorted_parts]
            if len(parts) != 8 or any(p != parts[0] for p in parts):
                fail(f"{self.name}: the view dependent functions draw different parts")
            self._run(self.functions["Fish_1"])
        else:
            for call in self._calls(draw):
                self._run(self.functions[call])

        if self.polygon_count != text.count("glBegin(GL_POLYGON)"):
            fail(f"{self.name}: converted {self.polygon_count} polygons, "
                 f"the source has {text.count('glBegin(GL_POLYGON)')}")

    def _calls(self, body):
        return [m[1] for m in STATEMENT_RE.finditer(body) if m[1] in self.functions]

    def _read_deforms(self, body):
        matches = list(DEFORM_RE.finditer(body))
        if len(matches) != len(re.findall(r"^\s*P\d+\[", body, re.M)):
            fail(f"{self.name}: unsupported deformation")
        for target, axis, source, source_axis, channel, weight in (m.groups() for m in matches):
            if target != source or axis != source_axis or axis == "2":
                fail(f"{self.name}: unsupported deformation of {target}")
            deform = self.deforms.setdefault(target, [0.0, 0.0, 0.0, 0.0])
            deform[int(axis) * 2] = float(CHANNELS[channel])
            deform[int(axis) * 2 + 1] = float(weight or 1.0)

    def _run(self, body):
        for call, argument in STATEMENT_RE.findall(body):
            if call in self.functions:
                self._run(self.functions[call])
            elif call == "glNormal3fv":
                self._normal = argument
            elif call == "glBegin":
                if argument != "GL_POLYGON":
                    fail(f"{self.name}: unsupported primitive {argument}")
                self._polygon = []
            elif call == "glVertex3fv":
                self._polygon.append(self._vertex(argument))
            elif call == "glEnd":
                p = self._polygon
                for i in range(1, len(p) - 1):
                    self.indices += [p[0], p[i], p[i + 1]]
                self.polygon_count += 1
            elif call not in ("glEnable", "glDisable"):  # Render state is up to the engine
                fail(f"{self.name}: unsupported call {call}")

    def _vertex(self, point):
        key = (point, self._normal)
        if key not in self._lookup:
            position = list(self.vectors[point])
            deform = self.deforms.get(point, [0.0, 0.0, 0.0, 0.0])
            for axis in (0, 1):
                if deform[axis * 2 + 1] != 0.0:  # Written every frame from the rest position
                    position[axis] = self.vectors["i" + point][axis]
            self._lookup[key] = len(self.vertices)
            self.vertices.append((position, self.vectors[self._normal], deform))
        return self._lookup[key]

    def front_facing_ratio(self):
        """How many triangles face the same way as their normals."""
        same = total = 0
        for t in range(0, len(self.indices), 3):
            a, b, c = (self.vertices[i] for i in self.indices[t:t + 3])
            u = [b[0][i] - a[0][i] for i in range(3)]
            v = [c[0][i] - a[0][i] for i in range(3)]
            face = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            normal = [a[1][i] + b[1][i] + c[1][i] for i in range(3)]
            total += 1
            same += sum(f * n for f, n in zip(face, normal)) > 0.0
        return same / total


def number(value):
    text = f"{value:.6f}".rstrip("0")
    return (text + "0" if text.endswith(".") else text) + "f"


def vector(values):
    return "{" + ", ".join(map(number, values)) + "}"


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    source = Path(sys.argv[1])
    header = (source / "dolphin.c").read_text(encoding="latin-1")
    # The SGI notice has to stay with the data
    notice = re.search(r"/\*\*\n \* \(c\) Copyright.*?\*/", header, re.S)
    if notice is None:
        fail("copyright notice not found")

    out = ["// Generated by convert_models.py from the GLUT atlantis demo. Do not edit.", "",
           "/* Copyright (c) Mark J. Kilgard, 1994. */", "", notice[0], "",
           '#include "FishMeshData.h"', "", "// clang-format off", "namespace {", ""]
    accessors = []
    for name, draw_function in (("shark", "DrawShark"), ("dolphin", "DrawDolphin"),
                                ("whale", "DrawWhale")):
        model = Model(source / f"{name}.c", draw_function)
        print(f"{name}: {model.polygon_count} polygons, {len(model.vertices)} vertices, "
              f"{len(model.indices) // 3} triangles, {len(model.deforms)} deformed points, "
              f"{model.front_facing_ratio():.1%} facing along their normals")
        title = name.capitalize()
        out.append(f"const FishVertex {name}Vertices[] = {{")
        out += [f"    {{{vector(p)}, {vector(n)}, {vector(d)}}}," for p, n, d in model.vertices]
        out += ["};", "", f"const uint32_t {name}Indices[] = {{"]
        out += ["    " + ", ".join(map(str, model.indices[i:i + 18])) + ","
                for i in range(0, len(model.indices), 18)]
        out += ["};", ""]
        accessors += [f"FishMeshData get{title}MeshData()", "{",
                      f"    return {{{name}Vertices, {name}Indices}};", "}", ""]
    out += ["} // namespace", "// clang-format on", ""] + accessors
    Path(sys.argv[2]).write_text("\n".join(out).rstrip("\n") + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()

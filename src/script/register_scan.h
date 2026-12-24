// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Channels a script declares with ui.register, read from its syntax tree: shared by the slides and by the core

#pragma once

inline constexpr const char* register_scan_source = R"PY(
import ast

def registered_channels(code):
    try:
        tree = ast.parse(code, '<script>')
    except SyntaxError:
        return []
    found = []
    for node in ast.walk(tree):
        if not (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
                and isinstance(node.func.value, ast.Name) and node.func.value.id == 'ui'
                and node.func.attr == 'register'):
            continue
        args = dict(zip(('name', 'direction'), node.args))
        args.update((kw.arg, kw.value) for kw in node.keywords)
        name = args.get('name')
        direction = args.get('direction', ast.Constant(value='inout'))
        if isinstance(name, ast.Constant) and isinstance(name.value, str) and name.value and isinstance(direction, ast.Constant) and direction.value in ('in', 'out', 'inout'):
            found.append((node.lineno, node.col_offset, name.value, direction.value))
    return [(name, direction) for _, _, name, direction in sorted(found)]
)PY";

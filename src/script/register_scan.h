// Evisto - Copyright (C) 2026 Thomas Gourgnier - SPDX-License-Identifier: AGPL-3.0-or-later

// Channels and properties which a script declares with ui.register and ui.property, read from its syntax tree: shared by the slides and by the core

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

def channel_descriptions(code):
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
        args = dict(zip(('name', 'direction', 'kind', 'label', 'low', 'high'), node.args))
        args.update((kw.arg, kw.value) for kw in node.keywords)
        try:
            values = {key: ast.literal_eval(value) for key, value in args.items()}
        except (ValueError, SyntaxError):
            continue
        name, low, high = values.get('name'), values.get('low'), values.get('high')
        ranged = isinstance(low, (int, float)) and isinstance(high, (int, float))
        kind = values.get('kind') or ('number' if ranged else '')
        label = values.get('label') or ''
        if isinstance(name, str) and name and isinstance(kind, str) and isinstance(label, str) and (kind or label):
            found.append((name, kind, label, float(low) if ranged else 0.0, float(high) if ranged else 0.0))
    return found

def registered_properties(code):
    try:
        tree = ast.parse(code, '<script>')
    except SyntaxError:
        return []
    found = []
    for node in ast.walk(tree):
        if not (isinstance(node, ast.Call) and isinstance(node.func, ast.Attribute)
                and isinstance(node.func.value, ast.Name) and node.func.value.id == 'ui'
                and node.func.attr == 'property'):
            continue
        args = dict(zip(('name', 'default', 'kind', 'options'), node.args))
        args.update((kw.arg, kw.value) for kw in node.keywords)
        try:
            values = {key: ast.literal_eval(value) for key, value in args.items()}
        except (ValueError, SyntaxError):
            continue
        if isinstance(values.get('name'), str) and values['name']:
            found.append((node.lineno, node.col_offset, values))
    return [values for _, _, values in sorted(found, key=lambda f: f[:2])]
)PY";

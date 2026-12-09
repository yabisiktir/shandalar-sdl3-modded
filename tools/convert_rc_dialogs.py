#!/usr/bin/env python3
"""Convert the DIALOG/DIALOGEX resources of an original .rc file into C.

The SDL3 port has no resource compiler, so dialogs become packed Win32
DLGTEMPLATE arrays that the Win32 shim builds with DialogBoxParamA and
CreateDialogParamA once they are registered by name or ordinal.

    python3 tools/convert_rc_dialogs.py src/magic/magic.rc \
        src/magic/src/magic_shell_resources.c magic_shell_register_resources

DIALOGEX resources are emitted as plain DLGTEMPLATEs (the shim ignores the
extended fields). Only the CONTROL statement form is supported, which is what
the decompiled .rc files use.
"""
import re
import struct
import sys

CONSTANTS = {
    # Window styles
    "WS_POPUP": 0x80000000, "WS_CHILD": 0x40000000, "WS_VISIBLE": 0x10000000,
    "WS_DISABLED": 0x08000000, "WS_CAPTION": 0x00C00000, "WS_BORDER": 0x00800000,
    "WS_VSCROLL": 0x00200000, "WS_HSCROLL": 0x00100000, "WS_SYSMENU": 0x00080000,
    "WS_THICKFRAME": 0x00040000, "WS_GROUP": 0x00020000, "WS_TABSTOP": 0x00010000,
    "WS_EX_TRANSPARENT": 0x20, "WS_EX_CLIENTEDGE": 0x200, "WS_EX_STATICEDGE": 0x20000,
    # Dialog styles
    "DS_ABSALIGN": 0x01, "DS_SETFONT": 0x40, "DS_MODALFRAME": 0x80,
    "DS_3DLOOK": 0x04, "DS_CENTER": 0x800,
    # Buttons
    "BS_PUSHBUTTON": 0x0, "BS_DEFPUSHBUTTON": 0x1, "BS_AUTOCHECKBOX": 0x3,
    "BS_AUTORADIOBUTTON": 0x9, "BS_GROUPBOX": 0x7, "BS_OWNERDRAW": 0xB,
    "BS_LEFTTEXT": 0x20, "BS_LEFT": 0x100,
    # Combo boxes, edits, list boxes, statics, up-down
    "CBS_DROPDOWNLIST": 0x3, "CBS_AUTOHSCROLL": 0x40, "CBS_SORT": 0x100,
    "ES_LEFT": 0x0, "ES_MULTILINE": 0x4, "ES_AUTOVSCROLL": 0x40,
    "ES_AUTOHSCROLL": 0x80, "ES_READONLY": 0x800,
    "LBS_NOINTEGRALHEIGHT": 0x100, "LBS_STANDARD": 0x00A00003,
    "SS_LEFT": 0x0, "SS_CENTER": 0x1, "SS_RIGHT": 0x2, "SS_BLACKFRAME": 0x7,
    "SS_NOPREFIX": 0x80, "SS_SUNKEN": 0x1000,
    "UDS_SETBUDDYINT": 0x2, "UDS_ALIGNRIGHT": 0x4, "UDS_AUTOBUDDY": 0x10,
    "UDS_ARROWKEYS": 0x20,
}
# Predefined control classes are stored as ordinals.
CLASS_ORDINALS = {"BUTTON": 0x80, "EDIT": 0x81, "STATIC": 0x82,
                  "LISTBOX": 0x83, "SCROLLBAR": 0x84, "COMBOBOX": 0x85}


def tokenize(line):
    """Split a statement into comma-separated fields, honouring quotes."""
    fields, current, quoted = [], "", False
    i = 0
    while i < len(line):
        ch = line[i]
        if ch == '"':
            if quoted and i + 1 < len(line) and line[i + 1] == '"':
                current += '"'
                i += 2
                continue
            quoted = not quoted
            current += ch
        elif ch == "," and not quoted:
            fields.append(current.strip())
            current = ""
        else:
            current += ch
        i += 1
    if current.strip():
        fields.append(current.strip())
    return fields


def unquote(text):
    text = text.strip()
    if text.startswith('"') and text.endswith('"'):
        return text[1:-1]
    return text


def evaluate(expression):
    value = 0
    for term in expression.split("|"):
        term = term.strip()
        negate = term.startswith("NOT ")
        if negate:
            term = term[4:].strip()
        if re.fullmatch(r"-?(0x[0-9a-fA-F]+|\d+)L?", term):
            number = int(term.rstrip("L"), 0)
        elif term in CONSTANTS:
            number = CONSTANTS[term]
        else:
            raise ValueError("unknown constant %r" % term)
        value = value & ~number if negate else value | number
    return value & 0xFFFFFFFF


def utf16(text):
    words = list(struct.unpack("<%dH" % (len(text.encode("utf-16-le")) // 2),
                               text.encode("utf-16-le"))) if text else []
    return words + [0]


def build_template(dialog):
    words = []

    def dword(value):
        words.extend([value & 0xFFFF, (value >> 16) & 0xFFFF])

    def align():
        if len(words) % 2:
            words.append(0)

    style = dialog["style"]
    if dialog["font"]:
        style |= CONSTANTS["DS_SETFONT"]
    dword(style)
    dword(dialog["exstyle"])
    words.append(len(dialog["controls"]))
    words.extend(v & 0xFFFF for v in dialog["rect"])
    words.append(0)                      # no menu
    words.append(0)                      # default dialog class
    words.extend(utf16(dialog["caption"]))
    if dialog["font"]:
        words.append(dialog["font"][0])
        words.extend(utf16(dialog["font"][1]))
    for control in dialog["controls"]:
        align()
        dword(control["style"])
        dword(control["exstyle"])
        words.extend(v & 0xFFFF for v in control["rect"])
        words.append(control["id"] & 0xFFFF)
        class_name = control["class"]
        if class_name.upper() in CLASS_ORDINALS:
            words.extend([0xFFFF, CLASS_ORDINALS[class_name.upper()]])
        else:
            words.extend(utf16(class_name))
        words.extend(utf16(control["text"]))
        words.append(0)                  # no creation data
    return words


def parse(path):
    with open(path, "r", encoding="latin-1") as source:
        lines = [line.rstrip("\n") for line in source]
    dialogs = []
    i = 0
    header = re.compile(r"^(\S+)\s+(DIALOG|DIALOGEX)\s+(.*)$")
    while i < len(lines):
        match = header.match(lines[i].strip())
        if not match:
            i += 1
            continue
        name, _, rect = match.groups()
        dialog = {"name": name, "rect": [int(v, 0) for v in tokenize(rect)[:4]],
                  "style": 0, "exstyle": 0, "caption": "", "font": None, "controls": []}
        i += 1
        while i < len(lines) and lines[i].strip() not in ("{", "BEGIN"):
            statement = lines[i].strip()
            keyword, _, rest = statement.partition(" ")
            if keyword == "STYLE":
                dialog["style"] = evaluate(rest)
            elif keyword == "EXSTYLE":
                dialog["exstyle"] = evaluate(rest)
            elif keyword == "CAPTION":
                dialog["caption"] = unquote(rest)
            elif keyword == "FONT":
                fields = tokenize(rest)
                dialog["font"] = (int(fields[0], 0), unquote(fields[1]))
            i += 1
        i += 1
        while i < len(lines) and lines[i].strip() not in ("}", "END"):
            statement = lines[i].strip()
            if statement.startswith("CONTROL "):
                fields = tokenize(statement[len("CONTROL "):])
                control = {"text": unquote(fields[0]), "id": int(fields[1], 0),
                           "class": unquote(fields[2]), "style": evaluate(fields[3]),
                           "rect": [int(v, 0) for v in fields[4:8]],
                           "exstyle": evaluate(fields[8]) if len(fields) > 8 else 0}
                dialog["controls"].append(control)
            elif statement:
                raise ValueError("%s: unsupported dialog statement %r" % (name, statement))
            i += 1
        dialogs.append(dialog)
        i += 1
    return dialogs


def c_identifier(name):
    return "dialog_" + re.sub(r"\W", "_", name.lower())


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    rc_path, output_path, function_name = sys.argv[1:]
    dialogs = parse(rc_path)
    out = []
    out.append("/* Generated by tools/convert_rc_dialogs.py from %s. Do not edit. */"
               % rc_path.replace("\\", "/").split("src/", 1)[-1])
    out.append("#include <windows.h>\n")
    out.append("/* The shim walks templates with DWORD alignment relative to memory. */")
    out.append("#if defined(_MSC_VER)\n#define RC_ALIGN __declspec(align(4))\n#else\n"
               "#define RC_ALIGN __attribute__((aligned(4)))\n#endif\n")
    for dialog in dialogs:
        words = build_template(dialog)
        out.append("/* %s */" % dialog["name"])
        out.append("static RC_ALIGN const WORD %s[] = {" % c_identifier(dialog["name"]))
        for start in range(0, len(words), 12):
            out.append("  " + ", ".join("0x%04x" % w for w in words[start:start + 12]) + ",")
        out.append("};\n")
    out.append("void %s(void)\n{" % function_name)
    for dialog in dialogs:
        name = dialog["name"]
        key = ("MAKEINTRESOURCEA(%s)" % name) if name.isdigit() else ('"%s"' % name)
        out.append("  shandalar_win32_register_dialog_template(%s, (const DLGTEMPLATE *)%s);"
                   % (key, c_identifier(name)))
    out.append("}")
    with open(output_path, "w", newline="\n") as output:
        output.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()

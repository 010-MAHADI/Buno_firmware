#!/usr/bin/env python3
"""Generate C headers and Python bindings from shared/protocol/protocol.yaml."""

from __future__ import annotations

import argparse
import pathlib
import sys
from typing import Any

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCHEMA_PATH = ROOT / "shared" / "protocol" / "protocol.yaml"
MIND_HEADER = ROOT / "firmware_mind" / "main" / "buno" / "protocol_gen.h"
BODY_HEADER = ROOT / "firmware_body" / "main" / "protocol_gen.h"
PY_OUT = ROOT / "tools" / "buno_protocol.py"

TYPE_MAP = {
    "u8": ("uint8_t", "B", 1),
    "i8": ("int8_t", "b", 1),
    "u16": ("uint16_t", "H", 2),
    "i16": ("int16_t", "h", 2),
    "u32": ("uint32_t", "I", 4),
    "i32": ("int32_t", "i", 4),
    "u64": ("uint64_t", "Q", 8),
    "i64": ("int64_t", "q", 8),
}


def _parse_scalar(raw: str) -> Any:
    val = raw.strip()
    if val in ("true", "True"):
        return True
    if val in ("false", "False"):
        return False
    if (val.startswith('"') and val.endswith('"')) or (val.startswith("'") and val.endswith("'")):
        return val[1:-1]
    if val.startswith("0x") or val.startswith("0X"):
        return int(val, 16)
    try:
        return int(val)
    except ValueError:
        return val


def _load_yaml(path: pathlib.Path) -> dict[str, Any]:
    try:
        import yaml  # type: ignore

        with path.open("r", encoding="utf-8") as f:
            return yaml.safe_load(f)
    except ImportError:
        pass

    # Minimal indentation-based parser sufficient for shared/protocol/protocol.yaml
    lines = path.read_text(encoding="utf-8").splitlines()
    tokens: list[tuple[int, str]] = []
    for line in lines:
        stripped = line.split("#", 1)[0].rstrip()
        if not stripped.strip():
            continue
        indent = len(stripped) - len(stripped.lstrip(" "))
        tokens.append((indent, stripped.lstrip(" ")))

    def parse_block(idx: int, min_indent: int) -> tuple[Any, int]:
        if idx >= len(tokens):
            return {}, idx
        if tokens[idx][1].startswith("- "):
            arr: list[Any] = []
            list_indent = tokens[idx][0]
            while idx < len(tokens) and tokens[idx][0] == list_indent and tokens[idx][1].startswith("- "):
                item_text = tokens[idx][1][2:].strip()
                idx += 1
                item_obj: dict[str, Any] = {}
                if ":" in item_text:
                    k, v = item_text.split(":", 1)
                    v = v.strip()
                    if v == "":
                        child, idx = parse_block(idx, list_indent + 1)
                        item_obj[k.strip()] = child
                    else:
                        item_obj[k.strip()] = _parse_scalar(v)
                while idx < len(tokens) and tokens[idx][0] > list_indent:
                    sub_indent = tokens[idx][0]
                    sub_text = tokens[idx][1]
                    if sub_text.startswith("- "):
                        break
                    k, v = sub_text.split(":", 1)
                    v = v.strip()
                    idx += 1
                    if v == "":
                        child, idx = parse_block(idx, sub_indent + 1)
                        item_obj[k.strip()] = child
                    else:
                        item_obj[k.strip()] = _parse_scalar(v)
                arr.append(item_obj)
            return arr, idx

        obj: dict[str, Any] = {}
        block_indent = tokens[idx][0]
        while idx < len(tokens) and tokens[idx][0] >= min_indent:
            if tokens[idx][0] != block_indent:
                break
            text = tokens[idx][1]
            if text.startswith("- "):
                break
            k, v = text.split(":", 1)
            v = v.strip()
            idx += 1
            if v == "":
                child, idx = parse_block(idx, block_indent + 1)
                obj[k.strip()] = child
            else:
                obj[k.strip()] = _parse_scalar(v)
        return obj, idx

    parsed, _ = parse_block(0, 0)
    return parsed


def _render_c_header(schema: dict[str, Any]) -> str:
    meta = schema["meta"]
    flags = schema["flags"]
    enums = schema["enums"]
    messages = schema["messages"]

    lines = [
        "/* AUTO-GENERATED FILE — DO NOT EDIT DIRECTLY.",
        " * Source: shared/protocol/protocol.yaml",
        " * Generator: tools/gen_protocol.py",
        " */",
        "#pragma once",
        "",
        "#include <stdint.h>",
        "#include <stddef.h>",
        "#include <stdbool.h>",
        "#include <string.h>",
        "",
        "#ifdef __cplusplus",
        'extern "C" {',
        "#endif",
        "",
        f"#define BUNO_PROTO_VERSION_MAJOR {meta['version_major']}",
        f"#define BUNO_PROTO_VERSION_MINOR {meta['version_minor']}",
        f"#define BUNO_LINK_BAUD_RATE      {meta['baud_rate']}",
        f"#define BUNO_PROTO_MAX_PAYLOAD   {meta['max_payload']}",
        f"#define BUNO_FRAME_DELIMITER     0x{meta['frame_delimiter']:02X}u",
        f"#define BUNO_CRC16_POLY          0x{meta['crc_poly']:04X}u",
        f"#define BUNO_CRC16_INIT          0x{meta['crc_init']:04X}u",
        f"#define BUNO_HEARTBEAT_HZ        {meta['heartbeat_hz']}",
        f"#define BUNO_BODY_SAFE_TIMEOUT_MS {meta['body_safe_timeout_ms']}",
        f"#define BUNO_MIND_WARN_TIMEOUT_MS {meta['mind_warn_timeout_ms']}",
        f"#define BUNO_RESET_SILENCE_MS    {meta['reset_silence_ms']}",
        f"#define BUNO_MOUTH_LEVEL_HZ      {meta['mouth_level_hz']}",
        f"#define BUNO_MOUTH_STALE_MS      {meta['mouth_stale_ms']}",
        "#define BUNO_FRAME_MAX_RAW_SIZE  (6u + BUNO_PROTO_MAX_PAYLOAD + 2u)",
        "#define BUNO_FRAME_MAX_WIRE_SIZE (BUNO_FRAME_MAX_RAW_SIZE + (BUNO_FRAME_MAX_RAW_SIZE / 254u) + 3u)",
        "",
        "/* Frame flags */",
    ]
    for name, val in flags.items():
        lines.append(f"#define BUNO_FLAG_{name:<14} 0x{val:02X}u")

    lines.append("")
    lines.append("/* Message IDs */")
    lines.append("typedef enum {")
    for msg in messages:
        lines.append(f"    BUNO_MSG_{msg['name']:<18} = 0x{msg['id']:02X},")
    lines.append("} buno_msg_id_t;")
    lines.append("")

    for enum_name, items in enums.items():
        lines.append(f"typedef enum {{")
        for k, v in items.items():
            lines.append(f"    BUNO_{enum_name.upper()}_{k} = {v},")
        lines.append(f"    BUNO_{enum_name.upper()}_COUNT = {len(items)},")
        lines.append(f"}} buno_{enum_name}_t;")
        lines.append("")

    lines.extend([
        "typedef struct __attribute__((packed)) {",
        "    uint8_t type;",
        "    uint8_t flags;",
        "    uint16_t seq;",
        "    uint16_t len;",
        "} buno_frame_hdr_t;",
        "",
    ])

    for msg in messages:
        sname = f"buno_msg_{msg['name'].lower()}_t"
        lines.append("typedef struct __attribute__((packed)) {")
        for f in msg["fields"]:
            ctype = TYPE_MAP[f["type"]][0]
            lines.append(f"    {ctype} {f['name']};")
        lines.append(f"}} {sname};")
        lines.append("")

    lines.extend([
        "static inline uint16_t buno_crc16_ccitt(const uint8_t *data, size_t len) {",
        "    uint16_t crc = BUNO_CRC16_INIT;",
        "    for (size_t i = 0; i < len; ++i) {",
        "        crc ^= (uint16_t)data[i] << 8;",
        "        for (int b = 0; b < 8; ++b) {",
        "            crc = (crc & 0x8000u) ? (uint16_t)((crc << 1) ^ BUNO_CRC16_POLY) : (uint16_t)(crc << 1);",
        "        }",
        "    }",
        "    return crc;",
        "}",
        "",
        "static inline size_t buno_cobs_encode(const uint8_t *src, size_t len, uint8_t *dst) {",
        "    size_t read_idx = 0;",
        "    size_t write_idx = 1;",
        "    size_t code_idx = 0;",
        "    uint8_t code = 1;",
        "    while (read_idx < len) {",
        "        if (src[read_idx] == 0) {",
        "            dst[code_idx] = code;",
        "            code = 1;",
        "            code_idx = write_idx++;",
        "            read_idx++;",
        "        } else {",
        "            dst[write_idx++] = src[read_idx++];",
        "            code++;",
        "            if (code == 0xFF) {",
        "                dst[code_idx] = code;",
        "                code = 1;",
        "                code_idx = write_idx++;",
        "            }",
        "        }",
        "    }",
        "    dst[code_idx] = code;",
        "    return write_idx;",
        "}",
        "",
        "static inline size_t buno_cobs_decode(const uint8_t *src, size_t len, uint8_t *dst) {",
        "    size_t read_idx = 0;",
        "    size_t write_idx = 0;",
        "    while (read_idx < len) {",
        "        uint8_t code = src[read_idx];",
        "        if (code == 0 || read_idx + code > len) {",
        "            return 0;",
        "        }",
        "        read_idx++;",
        "        for (uint8_t i = 1; i < code; ++i) {",
        "            dst[write_idx++] = src[read_idx++];",
        "        }",
        "        if (code < 0xFF && read_idx < len) {",
        "            dst[write_idx++] = 0;",
        "        }",
        "    }",
        "    return write_idx;",
        "}",
        "",
        "static inline size_t buno_frame_encode_with_scratch(",
        "    uint8_t type,",
        "    uint8_t flags,",
        "    uint16_t seq,",
        "    const void *payload,",
        "    uint16_t len,",
        "    uint8_t *out_wire,",
        "    size_t out_cap,",
        "    uint8_t *raw_scratch,",
        "    size_t scratch_cap",
        ") {",
        "    if (out_wire == NULL || raw_scratch == NULL || len > BUNO_PROTO_MAX_PAYLOAD) {",
        "        return 0;",
        "    }",
        "    if (len > 0 && payload == NULL) {",
        "        return 0;",
        "    }",
        "    size_t raw_len = sizeof(buno_frame_hdr_t) + (size_t)len + 2u;",
        "    if (scratch_cap < raw_len) {",
        "        return 0;",
        "    }",
        "    size_t max_cobs = raw_len + (raw_len / 254u) + 2u;",
        "    if (out_cap < max_cobs + 1u) {",
        "        return 0;",
        "    }",
        "    buno_frame_hdr_t hdr = {",
        "        .type = type,",
        "        .flags = flags,",
        "        .seq = seq,",
        "        .len = len,",
        "    };",
        "    memcpy(raw_scratch, &hdr, sizeof(hdr));",
        "    if (len > 0) {",
        "        memcpy(raw_scratch + sizeof(hdr), payload, len);",
        "    }",
        "    uint16_t crc = buno_crc16_ccitt(raw_scratch, sizeof(hdr) + (size_t)len);",
        "    raw_scratch[sizeof(hdr) + (size_t)len] = (uint8_t)(crc & 0xFFu);",
        "    raw_scratch[sizeof(hdr) + (size_t)len + 1u] = (uint8_t)((crc >> 8) & 0xFFu);",
        "    size_t cobs_len = buno_cobs_encode(raw_scratch, raw_len, out_wire);",
        "    out_wire[cobs_len++] = BUNO_FRAME_DELIMITER;",
        "    return cobs_len;",
        "}",
        "",
        "static inline size_t buno_frame_encode(",
        "    uint8_t type,",
        "    uint8_t flags,",
        "    uint16_t seq,",
        "    const void *payload,",
        "    uint16_t len,",
        "    uint8_t *out_wire,",
        "    size_t out_cap",
        ") {",
        "    uint8_t raw[BUNO_FRAME_MAX_RAW_SIZE];",
        "    return buno_frame_encode_with_scratch(type, flags, seq, payload, len, out_wire, out_cap, raw, sizeof(raw));",
        "}",
        "",
        "static inline bool buno_frame_decode_with_scratch(",
        "    const uint8_t *cobs_buf,",
        "    size_t cobs_len,",
        "    buno_frame_hdr_t *out_hdr,",
        "    uint8_t *out_payload,",
        "    size_t payload_cap,",
        "    uint8_t *raw_scratch,",
        "    size_t scratch_cap",
        ") {",
        "    if (cobs_buf == NULL || out_hdr == NULL || raw_scratch == NULL || cobs_len == 0 || cobs_len > BUNO_FRAME_MAX_WIRE_SIZE || scratch_cap < cobs_len) {",
        "        return false;",
        "    }",
        "    size_t raw_len = buno_cobs_decode(cobs_buf, cobs_len, raw_scratch);",
        "    if (raw_len < sizeof(buno_frame_hdr_t) + 2u) {",
        "        return false;",
        "    }",
        "    size_t body_len = raw_len - 2u;",
        "    uint16_t expected_crc = (uint16_t)raw_scratch[body_len] | ((uint16_t)raw_scratch[body_len + 1u] << 8);",
        "    uint16_t actual_crc = buno_crc16_ccitt(raw_scratch, body_len);",
        "    if (expected_crc != actual_crc) {",
        "        return false;",
        "    }",
        "    buno_frame_hdr_t hdr;",
        "    memcpy(&hdr, raw_scratch, sizeof(hdr));",
        "    if (hdr.len > BUNO_PROTO_MAX_PAYLOAD || (sizeof(hdr) + (size_t)hdr.len) != body_len) {",
        "        return false;",
        "    }",
        "    if (hdr.len > 0) {",
        "        if (out_payload == NULL || hdr.len > payload_cap) {",
        "            return false;",
        "        }",
        "        memcpy(out_payload, raw_scratch + sizeof(hdr), hdr.len);",
        "    }",
        "    *out_hdr = hdr;",
        "    return true;",
        "}",
        "",
        "static inline bool buno_frame_decode(",
        "    const uint8_t *cobs_buf,",
        "    size_t cobs_len,",
        "    buno_frame_hdr_t *out_hdr,",
        "    uint8_t *out_payload,",
        "    size_t payload_cap",
        ") {",
        "    uint8_t raw[BUNO_FRAME_MAX_WIRE_SIZE];",
        "    return buno_frame_decode_with_scratch(cobs_buf, cobs_len, out_hdr, out_payload, payload_cap, raw, sizeof(raw));",
        "}",
        "",
        "#ifdef __cplusplus",
        "}",
        "#endif",
        "",
    ])
    return "\n".join(lines)


def _render_python(schema: dict[str, Any]) -> str:
    meta = schema["meta"]
    flags = schema["flags"]
    enums = schema["enums"]
    messages = schema["messages"]

    lines = [
        '"""AUTO-GENERATED FILE — DO NOT EDIT DIRECTLY.',
        "Source: shared/protocol/protocol.yaml",
        "Generator: tools/gen_protocol.py",
        '"""',
        "",
        "from __future__ import annotations",
        "from dataclasses import dataclass",
        "import struct",
        "from typing import ClassVar",
        "",
        f"PROTO_VERSION_MAJOR = {meta['version_major']}",
        f"PROTO_VERSION_MINOR = {meta['version_minor']}",
        f"LINK_BAUD_RATE = {meta['baud_rate']}",
        f"MAX_PAYLOAD = {meta['max_payload']}",
        f"FRAME_DELIMITER = 0x{meta['frame_delimiter']:02X}",
        f"CRC_POLY = 0x{meta['crc_poly']:04X}",
        f"CRC_INIT = 0x{meta['crc_init']:04X}",
        f"HEARTBEAT_HZ = {meta['heartbeat_hz']}",
        f"BODY_SAFE_TIMEOUT_MS = {meta['body_safe_timeout_ms']}",
        f"MIND_WARN_TIMEOUT_MS = {meta['mind_warn_timeout_ms']}",
        f"RESET_SILENCE_MS = {meta['reset_silence_ms']}",
        f"MOUTH_LEVEL_HZ = {meta['mouth_level_hz']}",
        f"MOUTH_STALE_MS = {meta['mouth_stale_ms']}",
        "",
    ]
    for name, val in flags.items():
        lines.append(f"FLAG_{name} = 0x{val:02X}")
    lines.append("")

    for enum_name, items in enums.items():
        lines.append(f"class {enum_name.title().replace('_', '')}:")
        for k, v in items.items():
            lines.append(f"    {k} = {v}")
        lines.append(f"    COUNT = {len(items)}")
        lines.append("")

    lines.append("class MsgId:")
    for msg in messages:
        lines.append(f"    {msg['name']} = 0x{msg['id']:02X}")
    lines.append("")

    lines.append("MSG_SPECS = {")
    for msg in messages:
        fmt = "<" + "".join(TYPE_MAP[f["type"]][1] for f in msg["fields"])
        fnames = [f["name"] for f in msg["fields"]]
        var_tail = bool(msg.get("variable_tail", False))
        lines.append(f"    0x{msg['id']:02X}: ({msg['name']!r}, {fmt!r}, {fnames!r}, {var_tail}),")
    lines.append("}")
    lines.append("")

    lines.extend([
        "def crc16_ccitt(data: bytes) -> int:",
        "    crc = CRC_INIT",
        "    for byte in data:",
        "        crc ^= byte << 8",
        "        for _ in range(8):",
        "            crc = ((crc << 1) ^ CRC_POLY) & 0xFFFF if (crc & 0x8000) else (crc << 1) & 0xFFFF",
        "    return crc",
        "",
        "def cobs_encode(data: bytes) -> bytes:",
        "    out = bytearray()",
        "    code_idx = 0",
        "    out.append(0)",
        "    code = 1",
        "    for b in data:",
        "        if b == 0:",
        "            out[code_idx] = code",
        "            code = 1",
        "            code_idx = len(out)",
        "            out.append(0)",
        "        else:",
        "            out.append(b)",
        "            code += 1",
        "            if code == 0xFF:",
        "                out[code_idx] = code",
        "                code = 1",
        "                code_idx = len(out)",
        "                out.append(0)",
        "    out[code_idx] = code",
        "    return bytes(out)",
        "",
        "def cobs_decode(data: bytes) -> bytes:",
        "    out = bytearray()",
        "    i = 0",
        "    n = len(data)",
        "    while i < n:",
        "        code = data[i]",
        "        if code == 0 or i + code > n:",
        '            raise ValueError("Invalid COBS frame")',
        "        i += 1",
        "        out.extend(data[i : i + code - 1])",
        "        i += code - 1",
        "        if code < 0xFF and i < n:",
        "            out.append(0)",
        "    return bytes(out)",
        "",
        "@dataclass",
        "class Frame:",
        "    msg_type: int",
        "    flags: int",
        "    seq: int",
        "    payload: bytes",
        "",
        "    HEADER_FMT: ClassVar[str] = '<BBHH'",
        "",
        "    def encode(self) -> bytes:",
        "        if len(self.payload) > MAX_PAYLOAD:",
        '            raise ValueError(f"Payload too large: {len(self.payload)}")',
        "        body = struct.pack(self.HEADER_FMT, self.msg_type, self.flags, self.seq & 0xFFFF, len(self.payload)) + self.payload",
        "        crc = crc16_ccitt(body)",
        "        raw = body + struct.pack('<H', crc)",
        "        return cobs_encode(raw) + bytes([FRAME_DELIMITER])",
        "",
        "    @classmethod",
        "    def decode(cls, encoded_without_delim: bytes) -> 'Frame':",
        "        raw = cobs_decode(encoded_without_delim)",
        "        if len(raw) < 8:",
        '            raise ValueError("Frame too short")',
        "        body, crc_bytes = raw[:-2], raw[-2:]",
        "        expected_crc = struct.unpack('<H', crc_bytes)[0]",
        "        actual_crc = crc16_ccitt(body)",
        "        if expected_crc != actual_crc:",
        '            raise ValueError(f"CRC mismatch: expected 0x{expected_crc:04X}, got 0x{actual_crc:04X}")',
        "        msg_type, flags, seq, plen = struct.unpack(cls.HEADER_FMT, body[:6])",
        "        payload = body[6:]",
        "        if plen != len(payload) or plen > MAX_PAYLOAD:",
        '            raise ValueError("Length mismatch")',
        "        return cls(msg_type=msg_type, flags=flags, seq=seq, payload=payload)",
        "",
        "def pack_payload(msg_type: int, *args: object, tail: bytes = b'') -> bytes:",
        "    _, fmt, _, var_tail = MSG_SPECS[msg_type]",
        "    base = struct.pack(fmt, *args)",
        "    if tail and not var_tail:",
        '        raise ValueError("Message does not support variable tail")',
        "    return base + tail",
        "",
        "def unpack_payload(msg_type: int, payload: bytes) -> tuple[dict[str, object], bytes]:",
        "    _, fmt, fields, var_tail = MSG_SPECS[msg_type]",
        "    size = struct.calcsize(fmt)",
        "    if len(payload) < size or (not var_tail and len(payload) != size):",
        '        raise ValueError("Invalid payload length")',
        "    vals = struct.unpack(fmt, payload[:size])",
        "    return dict(zip(fields, vals)), payload[size:]",
        "",
    ])
    return "\n".join(lines)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true", help="Verify generated files match schema without writing")
    args = parser.parse_args()

    schema = _load_yaml(SCHEMA_PATH)
    c_code = _render_c_header(schema)
    py_code = _render_python(schema)

    targets = [
        (MIND_HEADER, c_code),
        (BODY_HEADER, c_code),
        (PY_OUT, py_code),
    ]

    if args.check:
        mismatches = []
        for path, expected in targets:
            if not path.exists() or path.read_text(encoding="utf-8") != expected:
                mismatches.append(str(path.relative_to(ROOT)))
        if mismatches:
            print("Protocol artifacts out of date:", ", ".join(mismatches), file=sys.stderr)
            return 1
        print("All generated protocol files are up to date.")
        return 0

    for path, content in targets:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="utf-8", newline="\n")
        print(f"Generated {path.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

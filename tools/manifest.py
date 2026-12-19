"""Parser/writer for the observed Peer Pressure 1.0.477 update manifest.

All integers are big endian. Header field names beginning `unknown` are
deliberately uninterpreted; one sample does not establish their meaning.
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path, PureWindowsPath
import struct


def parse(data: bytes) -> dict:
    if len(data) < 48 or data[:4] != b"XBPP":
        raise ValueError("not a Peer Pressure manifest")
    size = struct.unpack_from(">I", data, 4)[0]
    if size != len(data):
        raise ValueError("manifest size mismatch")
    if hashlib.sha1(data[28:]).digest() != data[8:28]:
        raise ValueError("manifest body SHA-1 mismatch")
    unknown_1c, smc_version, version, offset, count = struct.unpack_from(">5I", data, 28)
    if offset != 48 or count > (len(data) - 48) // 28:
        raise ValueError("unsupported table layout")
    result = dict(unknown_1c=unknown_1c, smc_version_word=smc_version,
                  version_word=version, entries=[])
    seen = set()
    for _ in range(count):
        if offset + 25 > len(data):
            raise ValueError("truncated record")
        digest = data[offset:offset + 20]
        flags, length = struct.unpack_from(">IB", data, offset + 20)
        end = offset + 25 + length
        if end > len(data) or end % 4:
            raise ValueError("invalid padded path length")
        name_bytes = data[offset + 25:end]
        if b"\0" not in name_bytes:
            raise ValueError("unterminated path")
        name, padding = name_bytes.split(b"\0", 1)
        if any(padding):
            raise ValueError("nonzero path padding")
        name = name.decode("ascii")
        validate_path(name)
        if name.casefold() in seen:
            raise ValueError("duplicate manifest path")
        seen.add(name.casefold())
        result["entries"].append(dict(path=name, flags=flags, sha1=digest.hex()))
        offset = end
    if offset != len(data):
        raise ValueError("trailing manifest data")
    return result


def validate_path(name: str):
    p = PureWindowsPath(name)
    if not name or p.is_absolute() or p.drive or ".." in p.parts or ":" in name:
        raise ValueError("unsafe manifest path")


def encode(source: dict, payload_root: Path | None = None) -> bytes:
    records = bytearray()
    seen = set()
    for entry in source["entries"]:
        name = entry["path"]
        validate_path(name)
        if name.casefold() in seen:
            raise ValueError("duplicate manifest path")
        seen.add(name.casefold())
        raw_name = name.encode("ascii") + b"\0"
        length = ((len(raw_name) + 1 + 3) & ~3) - 1
        if length > 255:
            raise ValueError("manifest path exceeds one-byte field")
        if payload_root is not None:
            payload = payload_root.joinpath(*PureWindowsPath(name).parts)
            digest = hashlib.sha1(payload.read_bytes()).digest()
        else:
            digest = bytes.fromhex(entry["sha1"])
        if len(digest) != 20:
            raise ValueError("invalid file hash")
        records += digest + struct.pack(">IB", entry["flags"], length)
        records += raw_name.ljust(length, b"\0")
    body = struct.pack(">5I", source["unknown_1c"], source["smc_version_word"],
                       source["version_word"], 48, len(source["entries"])) + records
    return b"XBPP" + struct.pack(">I", len(body) + 28) + hashlib.sha1(body).digest() + body


def verify_payloads(source: dict, payload_root: Path) -> None:
    for entry in source["entries"]:
        payload = payload_root.joinpath(*PureWindowsPath(entry["path"]).parts)
        if hashlib.sha1(payload.read_bytes()).hexdigest() != entry["sha1"]:
            raise ValueError(f"payload hash mismatch: {entry['path']}")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("action", choices=["decode", "build", "verify"])
    p.add_argument("input", type=Path)
    p.add_argument("output", type=Path, nargs="?")
    p.add_argument("--payload-root", type=Path)
    args = p.parse_args()
    if args.action == "decode":
        source = parse(args.input.read_bytes())
        if args.payload_root:
            verify_payloads(source, args.payload_root)
        args.output.write_text(json.dumps(source, indent=2) + "\n")
    elif args.action == "build":
        result = encode(json.loads(args.input.read_text()), args.payload_root)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(result)
        print(f"Built {args.output}: {len(result)} bytes")
    else:
        source = parse(args.input.read_bytes())
        if args.payload_root:
            verify_payloads(source, args.payload_root)
        print(f"Verified {len(source['entries'])} manifest records")


if __name__ == "__main__":
    main()

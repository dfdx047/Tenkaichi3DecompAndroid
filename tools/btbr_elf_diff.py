#!/usr/bin/env python3
"""
DragonRage — Automated PS2 ELF + AFS Binary Audit & Diff Tool
Prepared for DBSBT: Versão Brasileira (Beta 5 — MaxBound Studios).

Usage:
    python3 tools/btbr_elf_diff.py \
        --mod-iso <path_to_beta5.iso> \
        --bt3-iso <path_to_bt3.iso_or_disc_dir> \
        --bt4-iso <path_to_bt4.iso_or_disc_dir> \
        --out reports/btbr_beta5_audit/

Supports PS2 ISO9660 images (.iso, including >4GB multi-extent files) as well as
already-extracted disc directories (e.g., isos/bt3_gamedata/disc).
"""

from __future__ import annotations

import argparse
import bisect
import hashlib
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from typing import BinaryIO, Dict, List, Optional, Tuple


# ---------------------------------------------------------------------------
# Data sources: ISO9660 parser (pure Python) + Directory fallback
# ---------------------------------------------------------------------------

@dataclass
class DiscEntry:
    path: str          # Uppercase slash-separated path without ;1 (e.g., "DATA/PZS3US1.AFS")
    size: int
    extents: List[Tuple[int, int]] = field(default_factory=list)  # list of (byte_offset, byte_len)
    disk_path: Optional[pathlib.Path] = None                      # set when backed by a directory


class DiscSource:
    """Unified read-only view over a PS2 ISO9660 image or an extracted disc/ folder."""

    def __init__(self, source_path: pathlib.Path):
        self.source_path = source_path.resolve()
        self.is_iso = self.source_path.is_file()
        self.fp: Optional[BinaryIO] = None
        self.volume_id: str = ""
        self.total_size: int = 0
        self.entries: Dict[str, DiscEntry] = {}  # UPPER_PATH -> DiscEntry

        if not self.source_path.exists():
            raise FileNotFoundError(f"Source not found: {self.source_path}")

        if self.is_iso:
            self.total_size = self.source_path.stat().st_size
            self.fp = self.source_path.open("rb")
            self._parse_iso9660()
        else:
            self._scan_directory()

    def close(self) -> None:
        if self.fp is not None:
            self.fp.close()
            self.fp = None

    def __enter__(self) -> "DiscSource":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    def _parse_iso9660(self) -> None:
        assert self.fp is not None
        # Primary Volume Descriptor starts at sector 16 (offset 0x8000)
        pvd = None
        for sec in range(16, 32):
            self.fp.seek(sec * 2048)
            buf = self.fp.read(2048)
            if len(buf) < 2048:
                break
            if buf[1:6] == b"CD001" and buf[0] == 1:
                pvd = buf
                break
            if buf[1:6] == b"CD001" and buf[0] == 255:
                break
        if pvd is None:
            raise ValueError(f"Not a valid ISO9660 image (no PVD found): {self.source_path}")

        self.volume_id = pvd[40:72].decode("ascii", errors="replace").strip()
        root_rec = pvd[156:190]
        root_lba = struct.unpack_from("<I", root_rec, 2)[0]
        root_len = struct.unpack_from("<I", root_rec, 10)[0]
        self._walk_iso_dir("", root_lba, root_len)

    def _walk_iso_dir(self, prefix: str, lba: int, length: int) -> None:
        assert self.fp is not None
        self.fp.seek(lba * 2048)
        data = self.fp.read(length)
        pos = 0
        pending_extents: Dict[str, List[Tuple[int, int]]] = {}
        while pos < len(data):
            rec_len = data[pos]
            if rec_len == 0:
                # Jump to next 2048-byte sector boundary
                pos = ((pos // 2048) + 1) * 2048
                continue
            if pos + rec_len > len(data) or rec_len < 33:
                break
            ext_lba = struct.unpack_from("<I", data, pos + 2)[0]
            ext_len = struct.unpack_from("<I", data, pos + 10)[0]
            flags = data[pos + 25]
            name_len = data[pos + 32]
            raw_name = data[pos + 33: pos + 33 + name_len]
            pos += rec_len

            if raw_name in (b"\x00", b"\x01"):
                continue
            name = raw_name.decode("latin-1", errors="replace").split(";")[0].rstrip(".")
            if not name:
                continue
            full_path = f"{prefix}/{name}" if prefix else name
            key = full_path.upper()

            is_dir = bool(flags & 0x02)
            is_multi_extent = bool(flags & 0x80)
            if is_dir:
                self._walk_iso_dir(full_path, ext_lba, ext_len)
            else:
                ext_list = pending_extents.setdefault(key, [])
                ext_list.append((ext_lba * 2048, ext_len))
                if not is_multi_extent:
                    total = sum(sz for _, sz in ext_list)
                    self.entries[key] = DiscEntry(path=key, size=total, extents=list(ext_list))
                    del pending_extents[key]

        # Flush any dangling multi-extent entries
        for key, ext_list in pending_extents.items():
            total = sum(sz for _, sz in ext_list)
            self.entries[key] = DiscEntry(path=key, size=total, extents=list(ext_list))

    def _scan_directory(self) -> None:
        self.volume_id = f"DIR:{self.source_path.name}"
        total = 0
        for root, _, files in os.walk(self.source_path):
            for fn in files:
                p = pathlib.Path(root) / fn
                rel = p.relative_to(self.source_path).as_posix().upper()
                sz = p.stat().st_size
                total += sz
                self.entries[rel] = DiscEntry(path=rel, size=sz, disk_path=p)
        self.total_size = total

    def list_files(self) -> List[DiscEntry]:
        return [self.entries[k] for k in sorted(self.entries)]

    def find(self, rel_path: str) -> Optional[DiscEntry]:
        return self.entries.get(rel_path.replace("\\", "/").lstrip("/").upper())

    def read_range(self, entry: DiscEntry, offset: int, length: int) -> bytes:
        if offset < 0 or length <= 0 or offset >= entry.size:
            return b""
        want = min(length, entry.size - offset)
        if entry.disk_path is not None:
            with entry.disk_path.open("rb") as f:
                f.seek(offset)
                return f.read(want)
        assert self.fp is not None
        out = bytearray()
        cur_logical = 0
        remaining = want
        for ext_off, ext_len in entry.extents:
            if remaining <= 0:
                break
            if offset >= cur_logical + ext_len:
                cur_logical += ext_len
                continue
            in_ext = max(0, offset - cur_logical)
            take = min(remaining, ext_len - in_ext)
            self.fp.seek(ext_off + in_ext)
            chunk = self.fp.read(take)
            out.extend(chunk)
            remaining -= len(chunk)
            cur_logical += ext_len
        return bytes(out)

    def read_all(self, entry: DiscEntry, max_bytes: Optional[int] = None) -> bytes:
        sz = entry.size if max_bytes is None else min(entry.size, max_bytes)
        return self.read_range(entry, 0, sz)

    def parse_system_cnf(self) -> Dict[str, str]:
        cnf = self.find("SYSTEM.CNF")
        if cnf is None:
            return {}
        text = self.read_all(cnf, max_bytes=8192).decode("latin-1", errors="replace")
        out: Dict[str, str] = {"_raw": text.strip()}
        for line in text.splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                out[k.strip().upper()] = v.strip()
        return out

    def detect_main_elf(self) -> Optional[DiscEntry]:
        cnf = self.parse_system_cnf()
        boot2 = cnf.get("BOOT2", "")
        if boot2:
            m = re.search(r"cdrom0:\\?([^;\s]+)", boot2, re.IGNORECASE)
            if m:
                cand = self.find(m.group(1))
                if cand is not None:
                    return cand
        # Fallback: standard PS2 serial executable in root
        elf_re = re.compile(r"^S[LC][A-Z]{2}_\d{3}\.\d{2}$", re.IGNORECASE)
        for k in sorted(self.entries):
            if "/" not in k and elf_re.match(k):
                return self.entries[k]
        # Secondary fallback: any root file starting with \x7fELF
        for k in sorted(self.entries):
            if "/" not in k and self.entries[k].size >= 64:
                if self.read_range(self.entries[k], 0, 4) == b"\x7fELF":
                    return self.entries[k]
        return None


# ---------------------------------------------------------------------------
# PS2 MIPS ELF32 Parser & Virtual-Address Image
# ---------------------------------------------------------------------------

@dataclass
class ElfSection:
    name: str
    sh_type: int
    flags: int
    vaddr: int
    offset: int
    size: int


@dataclass
class ElfSegment:
    p_type: int
    offset: int
    vaddr: int
    paddr: int
    filesz: int
    memsz: int
    flags: int


class Ps2Elf:
    def __init__(self, name: str, data: bytes):
        self.name = name
        self.data = data
        self.sha1 = hashlib.sha1(data).hexdigest()
        self.size = len(data)
        self.entry: int = 0
        self.machine: int = 0
        self.segments: List[ElfSegment] = []
        self.sections: List[ElfSection] = []
        self.sections_by_name: Dict[str, ElfSection] = {}
        self.mem_chunks: List[Tuple[int, bytes]] = []  # sorted non-overlapping (vaddr, bytes)

        if len(data) < 52 or data[:4] != b"\x7fELF":
            raise ValueError(f"{name}: not a valid ELF file")
        ei_class, ei_data = data[4], data[5]
        if ei_class != 1 or ei_data != 1:
            raise ValueError(f"{name}: expected ELF32 little-endian (MIPS EE), got class={ei_class} data={ei_data}")

        (
            _e_type, self.machine, _e_ver, self.entry,
            e_phoff, e_shoff, _e_flags, _e_ehsize,
            e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx,
        ) = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)

        # Program headers
        for i in range(e_phnum):
            off = e_phoff + i * e_phentsize
            if off + 32 > len(data):
                break
            p_type, p_off, p_va, p_pa, p_fsz, p_msz, p_flags, _p_align = struct.unpack_from("<IIIIIIII", data, off)
            self.segments.append(ElfSegment(p_type, p_off, p_va, p_pa, p_fsz, p_msz, p_flags))

        # Section headers
        if e_shoff and e_shnum and e_shentsize >= 40 and e_shoff + e_shnum * e_shentsize <= len(data):
            raw_secs = []
            for i in range(e_shnum):
                off = e_shoff + i * e_shentsize
                sh = struct.unpack_from("<IIIIIIIIII", data, off)
                raw_secs.append(sh)
            str_off = raw_secs[e_shstrndx][4] if 0 <= e_shstrndx < len(raw_secs) else 0
            for sh in raw_secs:
                sh_name, sh_type, sh_flags, sh_addr, sh_off, sh_size = sh[0], sh[1], sh[2], sh[3], sh[4], sh[5]
                if str_off and str_off + sh_name < len(data):
                    end = data.find(b"\x00", str_off + sh_name)
                    sname = data[str_off + sh_name: end if end != -1 else str_off + sh_name + 64].decode("ascii", errors="replace")
                else:
                    sname = f"sec_{sh_addr:08x}"
                sec = ElfSection(sname, sh_type, sh_flags, sh_addr, sh_off, sh_size)
                self.sections.append(sec)
                if sname and sname not in self.sections_by_name:
                    self.sections_by_name[sname] = sec

        # Build flat virtual address map from PT_LOAD segments (authoritative for PS2 EE loader)
        # Fallback to ALLOC non-NOBITS sections if no PT_LOAD exists
        ranges: List[Tuple[int, bytes]] = []
        load_segs = [s for s in self.segments if s.p_type == 1 and s.filesz > 0]
        if load_segs:
            for s in sorted(load_segs, key=lambda x: x.vaddr):
                blob = data[s.offset: s.offset + s.filesz]
                ranges.append((s.vaddr, blob))
        else:
            for s in sorted(self.sections, key=lambda x: x.vaddr):
                if (s.flags & 2) and s.sh_type != 8 and s.size > 0 and s.offset + s.size <= len(data):
                    ranges.append((s.vaddr, data[s.offset: s.offset + s.size]))
        self.mem_chunks = ranges

    def read_vaddr(self, vaddr: int, size: int) -> bytes:
        out = bytearray()
        cur = vaddr
        left = size
        while left > 0:
            found = False
            for base, blob in self.mem_chunks:
                if base <= cur < base + len(blob):
                    off = cur - base
                    take = min(left, len(blob) - off)
                    out.extend(blob[off: off + take])
                    cur += take
                    left -= take
                    found = True
                    break
            if not found:
                break
        return bytes(out)

    def vaddr_to_byte_map(self) -> Tuple[int, int, bytearray, bytearray]:
        """Returns (min_va, max_va, data_buf, valid_mask) covering all loaded bytes."""
        if not self.mem_chunks:
            return 0, 0, bytearray(), bytearray()
        lo = min(base for base, _ in self.mem_chunks)
        hi = max(base + len(blob) for base, blob in self.mem_chunks)
        span = hi - lo
        buf = bytearray(span)
        mask = bytearray(span)
        for base, blob in self.mem_chunks:
            off = base - lo
            buf[off: off + len(blob)] = blob
            mask[off: off + len(blob)] = b"\x01" * len(blob)
        return lo, hi, buf, mask

    def text_range(self) -> Tuple[int, int]:
        sec = self.sections_by_name.get(".text")
        if sec and sec.size > 0:
            return sec.vaddr, sec.vaddr + sec.size
        # Heuristic fallback: first executable PT_LOAD
        for seg in self.segments:
            if seg.p_type == 1 and (seg.flags & 1) and seg.filesz > 0:
                return seg.vaddr, seg.vaddr + seg.filesz
        if self.mem_chunks:
            b, d = self.mem_chunks[0]
            return b, b + len(d)
        return 0, 0

    def named_sections_for_diff(self) -> List[Tuple[str, int, int]]:
        """Returns list of (name, vaddr, size) for .text, .rodata, .data and other ALLOC non-NOBITS sections."""
        wanted = []
        for s in self.sections:
            if (s.flags & 2) and s.sh_type != 8 and s.size > 0 and s.vaddr > 0:
                wanted.append((s.name, s.vaddr, s.size))
        if wanted:
            return wanted
        # Stripped ELF without section headers: synthesize from PT_LOAD segments
        out = []
        for i, seg in enumerate(self.segments):
            if seg.p_type == 1 and seg.filesz > 0:
                tag = ".text" if (seg.flags & 1) else (".data" if (seg.flags & 2) else ".rodata")
                out.append((f"{tag}_seg{i}", seg.vaddr, seg.filesz))
        return out


# ---------------------------------------------------------------------------
# Repository Symbol Map Loader (splat config/symbols/*.txt)
# ---------------------------------------------------------------------------

class SymbolTable:
    def __init__(self) -> None:
        self.addrs: List[int] = []
        self.names: List[str] = []

    def load_repo(self, repo_root: pathlib.Path, extra_dirs: Optional[List[pathlib.Path]] = None) -> int:
        sym_map: Dict[int, str] = {}
        files: List[pathlib.Path] = []
        for rel in ("config/symbol_addrs.txt",):
            p = repo_root / rel
            if p.exists():
                files.append(p)
        sym_dir = repo_root / "config/symbols"
        if sym_dir.is_dir():
            files.extend(sorted(sym_dir.glob("*.txt")))
        if extra_dirs:
            for d in extra_dirs:
                if d.is_file():
                    files.append(d)
                elif d.is_dir():
                    files.extend(sorted(d.glob("*.txt")))

        sym_re = re.compile(r"^\s*([A-Za-z_.$][\w.$]*)\s*=\s*(0x[0-9A-Fa-f]+)\s*;")
        for f in files:
            try:
                for line in f.read_text(encoding="utf-8", errors="replace").splitlines():
                    line = line.split("//", 1)[0].strip()
                    m = sym_re.match(line)
                    if m:
                        name, addr = m.group(1), int(m.group(2), 16)
                        sym_map[addr] = name
            except OSError:
                continue

        items = sorted(sym_map.items())
        self.addrs = [a for a, _ in items]
        self.names = [n for _, n in items]
        return len(items)

    def resolve(self, vaddr: int) -> str:
        if not self.addrs:
            return f"0x{vaddr:08X}"
        idx = bisect.bisect_right(self.addrs, vaddr) - 1
        if idx < 0:
            return f"0x{vaddr:08X}"
        base = self.addrs[idx]
        name = self.names[idx]
        delta = vaddr - base
        if delta == 0:
            return name
        if delta < 0x10000:
            return f"{name}+0x{delta:X}"
        return f"0x{vaddr:08X} (after {name}+0x{delta:X})"


# ---------------------------------------------------------------------------
# MIPS32 Branch/Jump Hook & Code Cave Detector + Disassembler
# ---------------------------------------------------------------------------

MIPS_REGS = [
    "$zero", "$at", "$v0", "$v1", "$a0", "$a1", "$a2", "$a3",
    "$t0", "$t1", "$t2", "$t3", "$t4", "$t5", "$t6", "$t7",
    "$s0", "$s1", "$s2", "$s3", "$s4", "$s5", "$s6", "$s7",
    "$t8", "$t9", "$k0", "$k1", "$gp", "$sp", "$fp", "$ra",
]


def decode_mips_branch(pc: int, word: int) -> Optional[Tuple[str, int]]:
    """Decode MIPS jump/branch instruction -> (mnemonic, target_vaddr) or None."""
    op = (word >> 26) & 0x3F
    if op == 0x02:  # j
        target = ((pc + 4) & 0xF0000000) | ((word & 0x03FFFFFF) << 2)
        return ("j", target)
    if op == 0x03:  # jal
        target = ((pc + 4) & 0xF0000000) | ((word & 0x03FFFFFF) << 2)
        return ("jal", target)
    if op in (0x04, 0x05, 0x06, 0x07, 0x14, 0x15, 0x16, 0x17):
        imm = word & 0xFFFF
        if imm & 0x8000:
            imm -= 0x10000
        target = (pc + 4 + (imm << 2)) & 0xFFFFFFFF
        mnem = {
            0x04: "beq", 0x05: "bne", 0x06: "blez", 0x07: "bgtz",
            0x14: "beql", 0x15: "bnel", 0x16: "blezl", 0x17: "bgtzl",
        }[op]
        return (mnem, target)
    if op == 0x01:  # REGIMM
        rt = (word >> 16) & 0x1F
        if rt in (0x00, 0x01, 0x02, 0x03, 0x10, 0x11, 0x12, 0x13):
            imm = word & 0xFFFF
            if imm & 0x8000:
                imm -= 0x10000
            target = (pc + 4 + (imm << 2)) & 0xFFFFFFFF
            mnem = {
                0x00: "bltz", 0x01: "bgez", 0x02: "bltzl", 0x03: "bgezl",
                0x10: "bltzal", 0x11: "bgezal", 0x12: "bltzall", 0x13: "bgezall",
            }[rt]
            return (mnem, target)
    return None


def fallback_disasm_mips(base_va: int, code: bytes) -> List[str]:
    """Minimal built-in MIPS32 disassembler used only if no external disassembler is available."""
    lines = []
    for off in range(0, len(code) - 3, 4):
        pc = base_va + off
        w = struct.unpack_from("<I", code, off)[0]
        if w == 0:
            lines.append(f"  0x{pc:08X}:  {w:08X}    nop")
            continue
        br = decode_mips_branch(pc, w)
        if br:
            mnem, tgt = br
            lines.append(f"  0x{pc:08X}:  {w:08X}    {mnem} 0x{tgt:08X}")
            continue
        op = (w >> 26) & 0x3F
        rs = MIPS_REGS[(w >> 21) & 0x1F]
        rt = MIPS_REGS[(w >> 16) & 0x1F]
        rd = MIPS_REGS[(w >> 11) & 0x1F]
        imm = w & 0xFFFF
        simm = imm - 0x10000 if (imm & 0x8000) else imm
        if op == 0x00:
            fn = w & 0x3F
            if fn == 0x08:
                text = f"jr {rs}"
            elif fn == 0x09:
                text = f"jalr {rd}, {rs}"
            elif fn == 0x21:
                text = f"addu {rd}, {rs}, {rt}"
            elif fn == 0x25:
                text = f"or {rd}, {rs}, {rt}"
            else:
                text = f".word 0x{w:08X}  # special fn=0x{fn:02X}"
        elif op == 0x09:
            text = f"addiu {rt}, {rs}, {simm}"
        elif op == 0x0F:
            text = f"lui {rt}, 0x{imm:04X}"
        elif op == 0x0D:
            text = f"ori {rt}, {rs}, 0x{imm:04X}"
        elif op == 0x23:
            text = f"lw {rt}, {simm}({rs})"
        elif op == 0x2B:
            text = f"sw {rt}, {simm}({rs})"
        else:
            text = f".word 0x{w:08X}  # op=0x{op:02X}"
        lines.append(f"  0x{pc:08X}:  {w:08X}    {text}")
    return lines


def detect_disassembler() -> Tuple[str, Optional[str]]:
    for cand in ("mipsel-linux-gnu-objdump", "mips-linux-gnu-objdump", "llvm-objdump"):
        path = shutil.which(cand)
        if path:
            return (cand, path)
    try:
        import capstone  # type: ignore  # noqa: F401
        return ("capstone", "python-capstone")
    except ImportError:
        return ("builtin", None)


def disassemble_elf_range(
    tool_kind: str,
    tool_path: Optional[str],
    elf_file: pathlib.Path,
    start_va: int,
    end_va: int,
    raw_bytes: bytes,
) -> List[str]:
    if end_va <= start_va:
        return []
    if tool_kind == "llvm-objdump" and tool_path:
        cmd = [
            tool_path, "-d", "--triple=mipsel-unknown-linux-gnu", "--mcpu=mips3",
            f"--start-address=0x{start_va:x}", f"--stop-address=0x{end_va:x}",
            str(elf_file),
        ]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode == 0 and r.stdout.strip():
            lines = [ln for ln in r.stdout.splitlines() if re.match(r"^\s*[0-9a-fA-F]+:", ln)]
            if lines:
                return lines
    elif tool_kind in ("mipsel-linux-gnu-objdump", "mips-linux-gnu-objdump") and tool_path:
        cmd = [
            tool_path, "-D", "-b", "binary", "-m", "mips:5900", "-EL",
            f"--adjust-vma=0x{start_va:x}",
        ]
        with tempfile.NamedTemporaryFile(suffix=".bin") as tf:
            tf.write(raw_bytes)
            tf.flush()
            r = subprocess.run(cmd + [tf.name], capture_output=True, text=True)
            if r.returncode == 0 and r.stdout.strip():
                return [ln for ln in r.stdout.splitlines() if re.match(r"^\s*[0-9a-fA-F]+:", ln)]
    elif tool_kind == "capstone":
        import capstone  # type: ignore
        md = capstone.Cs(capstone.CS_ARCH_MIPS, capstone.CS_MODE_MIPS32 | capstone.CS_MODE_LITTLE_ENDIAN)
        return [f"  0x{ins.address:08X}:  {ins.mnemonic} {ins.op_str}" for ins in md.disasm(raw_bytes, start_va)]
    return fallback_disasm_mips(start_va, raw_bytes)


# ---------------------------------------------------------------------------
# Section & Binary Comparison Logic
# ---------------------------------------------------------------------------

def compare_elfs(base: Ps2Elf, mod: Ps2Elf) -> Dict[str, object]:
    """Compare two ELFs section-by-section and globally by MIPS virtual address."""
    sections_report = []
    # Always report canonical .text, .rodata, .data first, then any other sections from base
    base_secs = base.named_sections_for_diff()
    for name, va, size in base_secs:
        b_bytes = base.read_vaddr(va, size)
        m_bytes = mod.read_vaddr(va, size)
        common_len = min(len(b_bytes), len(m_bytes))
        identical = sum(1 for i in range(common_len) if b_bytes[i] == m_bytes[i])
        pct = (identical * 100.0 / size) if size > 0 else 0.0
        sections_report.append({
            "section": name,
            "vaddr": f"0x{va:08X}",
            "base_size": size,
            "mod_overlap": common_len,
            "identical_bytes": identical,
            "changed_bytes": size - identical,
            "identical_pct": round(pct, 4),
        })

    # Global comparison over union of loaded addresses
    b_lo, b_hi, b_buf, b_mask = base.vaddr_to_byte_map()
    m_lo, m_hi, m_buf, m_mask = mod.vaddr_to_byte_map()
    u_lo = min(b_lo, m_lo)
    u_hi = max(b_hi, m_hi)

    total_base_bytes = sum(b_mask)
    total_mod_bytes = sum(m_mask)
    identical_total = 0
    overlap_total = 0

    for va in range(u_lo, u_hi):
        bi = va - b_lo
        mi = va - m_lo
        has_b = 0 <= bi < len(b_mask) and b_mask[bi] == 1
        has_m = 0 <= mi < len(m_mask) and m_mask[mi] == 1
        if has_b and has_m:
            overlap_total += 1
            if b_buf[bi] == m_buf[mi]:
                identical_total += 1

    denom = max(total_base_bytes, total_mod_bytes, 1)
    overall_pct = identical_total * 100.0 / denom
    overlap_pct = (identical_total * 100.0 / overlap_total) if overlap_total else 0.0

    return {
        "base_name": base.name,
        "base_sha1": base.sha1,
        "base_loaded_bytes": total_base_bytes,
        "mod_loaded_bytes": total_mod_bytes,
        "overlap_bytes": overlap_total,
        "identical_bytes": identical_total,
        "overall_identical_pct": round(overall_pct, 4),
        "overlap_identical_pct": round(overlap_pct, 4),
        "sections": sections_report,
    }


@dataclass
class DiffBlock:
    start_va: int
    end_va: int
    section: str
    symbol: str
    kind: str  # "modified" or "new_region"

    @property
    def size(self) -> int:
        return self.end_va - self.start_va


@dataclass
class HookSite:
    pc: int
    mnemonic: str
    target_va: int
    source_symbol: str
    target_outside_base_text: bool
    old_word: int
    new_word: int


@dataclass
class CodeCave:
    start_va: int
    end_va: int
    callers: List[Dict[str, str]]
    section: str


def find_diff_blocks_hooks_and_caves(
    base: Ps2Elf,
    mod: Ps2Elf,
    syms: SymbolTable,
    merge_gap: int = 4,
) -> Tuple[List[DiffBlock], List[HookSite], List[CodeCave]]:
    b_lo, b_hi, b_buf, b_mask = base.vaddr_to_byte_map()
    m_lo, m_hi, m_buf, m_mask = mod.vaddr_to_byte_map()
    u_lo = min(b_lo, m_lo)
    u_hi = max(b_hi, m_hi)

    base_text_lo, base_text_hi = base.text_range()
    mod_secs = mod.named_sections_for_diff()

    def sec_of(va: int) -> str:
        for name, s_va, s_sz in mod_secs:
            if s_va <= va < s_va + s_sz:
                return name
        for name, s_va, s_sz in base.named_sections_for_diff():
            if s_va <= va < s_va + s_sz:
                return name
        return "(outside_sections)"

    # 1. Collect contiguous differing byte runs
    raw_runs: List[Tuple[int, int, str]] = []
    cur_start: Optional[int] = None
    cur_kind = ""
    for va in range(u_lo, u_hi):
        bi = va - b_lo
        mi = va - m_lo
        has_b = 0 <= bi < len(b_mask) and b_mask[bi] == 1
        has_m = 0 <= mi < len(m_mask) and m_mask[mi] == 1
        diff = False
        kind = ""
        if has_m and not has_b:
            diff = True
            kind = "new_region"
        elif has_b and has_m and b_buf[bi] != m_buf[mi]:
            diff = True
            kind = "modified"
        if diff:
            if cur_start is None:
                cur_start = va
                cur_kind = kind
            elif kind != cur_kind:
                raw_runs.append((cur_start, va, cur_kind))
                cur_start = va
                cur_kind = kind
        else:
            if cur_start is not None:
                raw_runs.append((cur_start, va, cur_kind))
                cur_start = None
    if cur_start is not None:
        raw_runs.append((cur_start, u_hi, cur_kind))

    # Merge nearby runs of the same kind within merge_gap bytes (instruction granularity)
    merged: List[Tuple[int, int, str]] = []
    for s, e, k in raw_runs:
        if merged and merged[-1][2] == k and s - merged[-1][1] <= merge_gap:
            merged[-1] = (merged[-1][0], e, k)
        else:
            merged.append((s, e, k))

    blocks: List[DiffBlock] = [
        DiffBlock(start_va=s, end_va=e, section=sec_of(s), symbol=syms.resolve(s), kind=k)
        for s, e, k in merged
    ]

    # 2. Scan 4-byte aligned modified words inside base .text for injected MIPS branches/jumps
    hooks: List[HookSite] = []
    cave_refs: Dict[int, List[HookSite]] = {}

    for blk in blocks:
        if blk.kind != "modified":
            continue
        if not (blk.start_va < base_text_hi and blk.end_va > base_text_lo):
            continue
        a_lo = max(blk.start_va & ~3, base_text_lo & ~3)
        a_hi = min((blk.end_va + 3) & ~3, base_text_hi)
        for pc in range(a_lo, a_hi, 4):
            mb = mod.read_vaddr(pc, 4)
            bb = base.read_vaddr(pc, 4)
            if len(mb) != 4 or len(bb) != 4 or mb == bb:
                continue
            old_w = struct.unpack("<I", bb)[0]
            new_w = struct.unpack("<I", mb)[0]
            br = decode_mips_branch(pc, new_w)
            if br is None:
                continue
            mnem, tgt = br
            # Check whether this branch/jump is newly injected or redirected compared to base
            old_br = decode_mips_branch(pc, old_w)
            if old_br == br:
                continue
            outside = not (base_text_lo <= tgt < base_text_hi)
            # Only flag branches pointing outside base .text OR j/jal redirected to a modified/new block
            tgt_in_new = any(b.start_va <= tgt < b.end_va for b in blocks)
            if outside or (mnem in ("j", "jal") and tgt_in_new):
                h = HookSite(
                    pc=pc,
                    mnemonic=mnem,
                    target_va=tgt,
                    source_symbol=syms.resolve(pc),
                    target_outside_base_text=outside,
                    old_word=old_w,
                    new_word=new_w,
                )
                hooks.append(h)
                if outside or tgt_in_new:
                    cave_refs.setdefault(tgt, []).append(h)

    # 3. Discover code caves from targets outside base .text (or newly added executable regions)
    caves: List[CodeCave] = []
    # Map each target to its enclosing diff block or estimate cave length until trailing zero padding / next target
    used_ranges: List[Tuple[int, int]] = []
    for tgt in sorted(cave_refs):
        # Find enclosing diff block if any
        enclosing = next((b for b in blocks if b.start_va <= tgt < b.end_va), None)
        if enclosing is not None:
            c_start = tgt & ~3
            c_end = min((enclosing.end_va + 3) & ~3, c_start + 0x1000)
            c_sec = sec_of(c_start)
        else:
            # Probe mod ELF for up to 512 bytes until 4 consecutive zero words
            c_start = tgt & ~3
            probe = mod.read_vaddr(c_start, 512)
            if not probe:
                # External RAM / dynamic overlay code cave (e.g., 0x003BE000+ loaded from BIN/DBZ4.BIN or BIN/DBZP.BIN)
                callers = [
                    {"pc": f"0x{h.pc:08X}", "insn": h.mnemonic, "symbol": h.source_symbol}
                    for h in cave_refs[tgt]
                ]
                caves.append(CodeCave(start_va=c_start, end_va=c_start, callers=callers, section="(external_overlay_or_ram)"))
                continue
            c_end = c_start + len(probe)
            zero_run = 0
            for off in range(0, len(probe) - 3, 4):
                w = struct.unpack_from("<I", probe, off)[0]
                if w == 0:
                    zero_run += 1
                    if zero_run >= 4:
                        c_end = c_start + off - 12
                        break
                else:
                    zero_run = 0
            c_end = max(c_end, c_start + 16)
            c_sec = sec_of(c_start)
        # Skip duplicate cave ranges already covered
        if any(lo <= c_start < hi for lo, hi in used_ranges):
            continue
        used_ranges.append((c_start, c_end))
        callers = [
            {"pc": f"0x{h.pc:08X}", "insn": h.mnemonic, "symbol": h.source_symbol}
            for h in cave_refs[tgt]
        ]
        caves.append(CodeCave(start_va=c_start, end_va=c_end, callers=callers, section=c_sec))

    return blocks, hooks, caves


# ---------------------------------------------------------------------------
# CRI AFS Table Auditor
# ---------------------------------------------------------------------------

@dataclass
class AfsSummary:
    path: str
    file_size: int
    valid_afs: bool
    format_kind: str
    entry_count: int
    non_empty_entries: int
    total_payload_bytes: int
    has_filename_dir: bool
    sample_names: List[str] = field(default_factory=list)


def _lcg_xor_u16(data: bytearray, seed: int) -> int:
    """Beta 5 (MaxBound Studios) 32-bit LCG halfword stream cipher from SLBR_220.78 @ 0x001050D8."""
    for i in range(0, len(data) - 1, 2):
        seed = (seed * 0x0019660D + 0x3C6EF35F) & 0xFFFFFFFF
        v = struct.unpack_from("<H", data, i)[0] ^ ((seed >> 16) & 0xFFFF)
        struct.pack_into("<H", data, i, v)
    return seed


def decode_beta5_ptinfo(disc: DiscSource, entry: DiscEntry, beta5_bin: bytes) -> Optional[Tuple[int, int, Tuple[int, ...]]]:
    """Decode CRI ADXF ptinfo for DATA/PAK3BR<n>.AFS using BOOT/BETA5.BIN."""
    m = re.search(r"PAK3BR(\d+)\.AFS$", entry.path)
    if not m or len(beta5_bin) < 0x100:
        return None
    ptid = int(m.group(1))
    if 0xB0 + (ptid + 1) * 16 > len(beta5_bin):
        return None
    first4 = disc.read_range(entry, 0, 4)
    if len(first4) < 4:
        return None
    seed = struct.unpack("<I", first4)[0]
    ent = bytearray(beta5_bin[0xB0 + ptid * 16: 0xB0 + (ptid + 1) * 16])
    seed2 = _lcg_xor_u16(ent, seed)
    off, sz, end, _unk = struct.unpack("<IIII", ent)
    if off + sz != end or sz < 0x11A or end > len(beta5_bin):
        return None
    pt = bytearray(beta5_bin[off: end])
    _lcg_xor_u16(pt, seed2)
    nfiles = struct.unpack_from("<I", pt, 8)[0]
    if nfiles <= 0 or 0x11A + nfiles * 2 > len(pt):
        return None
    hdr_scts = struct.unpack_from("<H", pt, 0x118)[0]
    scts = struct.unpack_from(f"<{nfiles}H", pt, 0x11A)
    return nfiles, hdr_scts, scts


def inspect_afs(
    disc: DiscSource,
    entry: DiscEntry,
    dbz4_index: Optional[bytes] = None,
    beta5_bin: Optional[bytes] = None,
) -> AfsSummary:
    hdr = disc.read_range(entry, 0, 8)
    if len(hdr) >= 8 and hdr[:4] in (b"AFS\x00", b"AFS "):
        count = struct.unpack_from("<I", hdr, 4)[0]
        if 0 < count <= 200_000:
            toc_bytes = disc.read_range(entry, 8, (count + 1) * 8)
            actual_entries = min(count, len(toc_bytes) // 8)
            non_empty = 0
            payload = 0
            for i in range(actual_entries):
                _off, sz = struct.unpack_from("<II", toc_bytes, i * 8)
                if sz > 0:
                    non_empty += 1
                    payload += sz

            has_dir = False
            samples: List[str] = []
            if len(toc_bytes) >= (count + 1) * 8:
                dir_off, dir_sz = struct.unpack_from("<II", toc_bytes, count * 8)
                if dir_off > 0 and dir_sz >= 48 and dir_off + 48 <= entry.size:
                    has_dir = True
                    sample_raw = disc.read_range(entry, dir_off, min(dir_sz, 48 * 8))
                    for i in range(0, len(sample_raw) - 47, 48):
                        nm = sample_raw[i: i + 32].split(b"\x00", 1)[0].decode("latin-1", errors="replace").strip()
                        if nm:
                            samples.append(nm)

            return AfsSummary(
                path=entry.path,
                file_size=entry.size,
                valid_afs=True,
                format_kind="CRI-AFS",
                entry_count=count,
                non_empty_entries=non_empty,
                total_payload_bytes=payload,
                has_filename_dir=has_dir,
                sample_names=samples[:6],
            )

    # BT4 / external BIN/DBZ4.BIN sector-table indexed AFS container
    if dbz4_index is not None:
        base_name = entry.path.rsplit("/", 1)[-1].lower().encode("ascii", errors="ignore") + b"\x00"
        pos = dbz4_index.find(base_name)
        if pos >= 16:
            at = pos - 16
            zero, hsize, count, dup = struct.unpack_from("<IIII", dbz4_index, at)
            if zero == 0 and count == dup and count > 0 and at + 0x11A + count * 2 <= len(dbz4_index):
                non_empty = 0
                payload = 0
                for i in range(count):
                    sectors = struct.unpack_from("<H", dbz4_index, at + 0x11A + i * 2)[0]
                    if sectors > 0:
                        non_empty += 1
                        payload += sectors * 2048
                return AfsSummary(
                    path=entry.path,
                    file_size=entry.size,
                    valid_afs=True,
                    format_kind="DBZ4-IDX",
                    entry_count=count,
                    non_empty_entries=non_empty,
                    total_payload_bytes=min(payload, entry.size) if entry.size > 0 else payload,
                    has_filename_dir=False,
                )

    # Beta 5 (MaxBound Studios) BOOT/BETA5.BIN LCG-encrypted CRI ADXF ptinfo
    if beta5_bin is not None:
        decoded = decode_beta5_ptinfo(disc, entry, beta5_bin)
        if decoded is not None:
            count, _hdr_scts, scts = decoded
            non_empty = sum(1 for s in scts if s > 0)
            payload = sum(scts) * 2048
            return AfsSummary(
                path=entry.path,
                file_size=entry.size,
                valid_afs=True,
                format_kind="BETA5-PTINFO",
                entry_count=count,
                non_empty_entries=non_empty,
                total_payload_bytes=min(payload, entry.size) if entry.size > 0 else payload,
                has_filename_dir=False,
            )

    return AfsSummary(entry.path, entry.size, False, "raw/unknown", 0, 0, 0, False)


def audit_afs_tables(disc: DiscSource) -> List[AfsSummary]:
    dbz4_entry = disc.find("BIN/DBZ4.BIN")
    dbz4_bytes = disc.read_all(dbz4_entry, max_bytes=16 << 20) if dbz4_entry else None
    beta5_entry = disc.find("BOOT/BETA5.BIN")
    beta5_bytes = disc.read_all(beta5_entry, max_bytes=4 << 20) if beta5_entry else None
    out = []
    for e in disc.list_files():
        if e.path.endswith(".AFS"):
            out.append(inspect_afs(disc, e, dbz4_index=dbz4_bytes, beta5_bin=beta5_bytes))
    return out


def audit_beta5_content_tables(disc: DiscSource) -> Optional[Dict[str, object]]:
    """Measure exact character, costume, stage and BGM counts from Beta 5 PAK3BR partitions."""
    beta5_entry = disc.find("BOOT/BETA5.BIN")
    if beta5_entry is None:
        return None
    beta5_bin = disc.read_all(beta5_entry, max_bytes=4 << 20)
    parts: Dict[int, Tuple[DiscEntry, List[Tuple[int, int]]]] = {}
    for ptid in range(5):
        e = disc.find(f"DATA/PAK3BR{ptid}.AFS")
        if e is None:
            continue
        dec = decode_beta5_ptinfo(disc, e, beta5_bin)
        if dec is None:
            continue
        _n, hdr_scts, scts = dec
        offs: List[Tuple[int, int]] = []
        cur = hdr_scts
        for s in scts:
            offs.append((cur * 2048, s * 2048))
            cur += s
        parts[ptid] = (e, offs)

    if 1 not in parts:
        return None

    e1, o1 = parts[1]
    # 1) ChrTblFile at PAK3BR1[3]
    chrtbl_slots = 0
    max_costumes = 0
    if len(o1) > 3:
        p3 = disc.read_range(e1, o1[3][0], o1[3][1])
        if len(p3) >= 12:
            _u0, chara_off, item_off = struct.unpack_from("<III", p3, 0)
            if item_off > chara_off and item_off <= len(p3):
                chrtbl_slots = (item_off - chara_off) // 0x3C
                for c in range(chrtbl_slots):
                    cost = struct.unpack_from("<H", p3, chara_off + c * 0x3C + 0x0A)[0] & 0xFF
                    if cost > max_costumes:
                        max_costumes = cost

    # 2) Stage PAKs (0x19 header, >= 512 KB) & ADX BGMs in PAK3BR1
    stage_count = 0
    max_stage_bytes = 0
    bgm_count = 0
    for off, sz in o1:
        if sz >= 2048:
            hdr = disc.read_range(e1, off, 4)
            if len(hdr) == 4:
                if hdr[:2] == b"\x80\x00":
                    bgm_count += 1
                elif sz >= 512 * 1024 and struct.unpack("<I", hdr)[0] == 0x19:
                    stage_count += 1
                    if sz > max_stage_bytes:
                        max_stage_bytes = sz

    # 3) Populated character model PAKs (0xFC) in PAK3BR3 & PAK3BR4
    populated_base_chars = 0
    populated_extra_chars = 0
    model_paks_p3 = 0
    model_paks_p4 = 0
    if 3 in parts:
        e3, o3 = parts[3]
        fc3 = [i for i, (off, sz) in enumerate(o3) if sz > 2048 and struct.unpack("<I", disc.read_range(e3, off, 4))[0] == 0xFC]
        model_paks_p3 = len(fc3)
        starts3: List[int] = []
        for x in fc3:
            if not starts3 or x - starts3[-1] >= 16:
                starts3.append(x)
        populated_base_chars = len(starts3)
    if 4 in parts:
        e4, o4 = parts[4]
        fc4 = [i for i, (off, sz) in enumerate(o4) if sz > 2048 and struct.unpack("<I", disc.read_range(e4, off, 4))[0] == 0xFC]
        model_paks_p4 = len(fc4)
        starts4: List[int] = []
        for x in fc4:
            if not starts4 or x - starts4[-1] >= 16:
                starts4.append(x)
        populated_extra_chars = len(starts4)

    return {
        "chrtbl_slots": chrtbl_slots,
        "populated_chars_total": populated_base_chars + populated_extra_chars,
        "populated_chars_pak3br3": populated_base_chars,
        "populated_chars_pak3br4": populated_extra_chars,
        "model_paks_pak3br3": model_paks_p3,
        "model_paks_pak3br4": model_paks_p4,
        "max_costumes_per_char": max_costumes,
        "stage_pak_count": stage_count,
        "max_stage_pak_bytes": max_stage_bytes,
        "bgm_adx_count": bgm_count,
    }


# ---------------------------------------------------------------------------
# Report Generation
# ---------------------------------------------------------------------------

def format_size(n: int) -> str:
    if n >= 1024 ** 3:
        return f"{n / (1024 ** 3):.2f} GB"
    if n >= 1024 ** 2:
        return f"{n / (1024 ** 2):.2f} MB"
    if n >= 1024:
        return f"{n / 1024:.1f} KB"
    return f"{n} B"


def run_audit(mod_path: pathlib.Path, bt3_path: Optional[pathlib.Path], bt4_path: Optional[pathlib.Path], out_dir: pathlib.Path) -> int:
    repo_root = pathlib.Path(__file__).resolve().parents[1]
    out_dir.mkdir(parents=True, exist_ok=True)
    elf_out = out_dir / "elfs"
    elf_out.mkdir(parents=True, exist_ok=True)

    print(f"[btbr_elf_diff] Mod source : {mod_path}")
    print(f"[btbr_elf_diff] BT3 source : {bt3_path}")
    print(f"[btbr_elf_diff] BT4 source : {bt4_path}")
    print(f"[btbr_elf_diff] Output dir : {out_dir}")

    # Load repo symbol tables
    syms = SymbolTable()
    extra_sym_dirs = [repo_root / "bt4/config/symbols", repo_root / "bt4/config/symbol_addrs.txt"]
    sym_count = syms.load_repo(repo_root, extra_dirs=[p for p in extra_sym_dirs if p.exists()])
    print(f"[btbr_elf_diff] Loaded {sym_count} MIPS symbols from repository config/")

    # Open sources
    with DiscSource(mod_path) as mod_disc:
        mod_cnf = mod_disc.parse_system_cnf()
        mod_elf_entry = mod_disc.detect_main_elf()
        if mod_elf_entry is None:
            raise RuntimeError(f"Could not locate main PS2 ELF in {mod_path}")
        mod_elf_bytes = mod_disc.read_all(mod_elf_entry)
        mod_elf = Ps2Elf(mod_elf_entry.path, mod_elf_bytes)
        mod_elf_file = elf_out / f"mod_{mod_elf_entry.path.replace('/', '_')}"
        mod_elf_file.write_bytes(mod_elf_bytes)

        # Write full ISO tree
        tree_lines = [
            f"Source: {mod_path}",
            f"Volume ID: {mod_disc.volume_id}",
            f"Total Size: {mod_disc.total_size:,} bytes ({format_size(mod_disc.total_size)})",
            f"Main ELF: {mod_elf_entry.path} ({mod_elf.size:,} bytes, SHA-1 {mod_elf.sha1})",
            "",
            "=== SYSTEM.CNF ===",
            mod_cnf.get("_raw", "(SYSTEM.CNF not present in source)"),
            "",
            "=== FILE TREE ===",
        ]
        highlighted_exts = (".AFS", ".ALG", ".DIR", ".UNK", ".PAK", ".BIN")
        mod_key_files = []
        for e in mod_disc.list_files():
            tag = ""
            if e.path == mod_elf_entry.path:
                tag = " [MAIN_ELF]"
            elif e.path in ("BIN/DBZP.BIN", "BIN/DBZ4.BIN") or e.path.endswith(highlighted_exts):
                tag = " [DATA/PKG]"
                mod_key_files.append(e)
            ext_info = f" ({len(e.extents)} extents)" if len(e.extents) > 1 else ""
            tree_lines.append(f"{e.size:14,d}  {e.path}{tag}{ext_info}")
        (out_dir / "iso_tree.txt").write_text("\n".join(tree_lines) + "\n", encoding="utf-8")

        mod_afs = audit_afs_tables(mod_disc)
        mod_beta5_tables = audit_beta5_content_tables(mod_disc)
        mod_dbzp = mod_disc.find("BIN/DBZP.BIN") or mod_disc.find("BOOT/DBSP.BIN")
        mod_dbz4 = mod_disc.find("BIN/DBZ4.BIN") or mod_disc.find("BOOT/BETA5.BIN")
        mod_dbzp_bytes = mod_disc.read_all(mod_dbzp) if mod_dbzp else None
        mod_dbz4_bytes = mod_disc.read_all(mod_dbz4) if mod_dbz4 else None

        # Compare against BT3 and BT4 bases
        bases: Dict[str, Tuple[Ps2Elf, List[AfsSummary], Optional[bytes], Optional[bytes]]] = {}
        comparisons: Dict[str, Dict[str, object]] = {}

        for label, bpath in (("BT3", bt3_path), ("BT4", bt4_path)):
            if bpath is None:
                continue
            with DiscSource(bpath) as bdisc:
                b_elf_entry = bdisc.detect_main_elf()
                if b_elf_entry is None:
                    print(f"[btbr_elf_diff] WARNING: no ELF found in {label} ({bpath})")
                    continue
                b_bytes = bdisc.read_all(b_elf_entry)
                b_elf = Ps2Elf(b_elf_entry.path, b_bytes)
                (elf_out / f"{label.lower()}_{b_elf_entry.path.replace('/', '_')}").write_bytes(b_bytes)
                b_afs = audit_afs_tables(bdisc)
                b_dbzp_e = bdisc.find("BIN/DBZP.BIN")
                b_dbz4_e = bdisc.find("BIN/DBZ4.BIN")
                bases[label] = (
                    b_elf,
                    b_afs,
                    bdisc.read_all(b_dbzp_e) if b_dbzp_e else None,
                    bdisc.read_all(b_dbz4_e) if b_dbz4_e else None,
                )
                comp = compare_elfs(b_elf, mod_elf)
                comparisons[label] = comp
                print(
                    f"[btbr_elf_diff] Similarity vs {label} ({b_elf.name}): "
                    f"overall={comp['overall_identical_pct']:.4f}% "
                    f"(overlap={comp['overlap_identical_pct']:.4f}%)"
                )

        if not bases:
            raise RuntimeError("At least one valid reference base (--bt3-iso or --bt4-iso) is required.")

        # Determine winning base tree
        winner_label = max(comparisons.keys(), key=lambda k: float(comparisons[k]["overall_identical_pct"]))
        winner_elf, winner_afs, winner_dbzp, winner_dbz4 = bases[winner_label]
        print(f"[btbr_elf_diff] Detected true parent base: {winner_label} ({winner_elf.name})")

        # Diff blocks, hooks & code caves vs winning base
        blocks, hooks, caves = find_diff_blocks_hooks_and_caves(winner_elf, mod_elf, syms)
        print(
            f"[btbr_elf_diff] Found {len(blocks)} diff blocks, "
            f"{len(hooks)} injected MIPS branch/jump hooks, "
            f"{len(caves)} code caves vs {winner_label}"
        )

        # Optional DBZP.BIN overlay comparison
        dbzp_diff_summary = None
        if mod_dbzp_bytes and winner_dbzp:
            clen = min(len(mod_dbzp_bytes), len(winner_dbzp))
            eq = sum(1 for i in range(clen) if mod_dbzp_bytes[i] == winner_dbzp[i])
            dbzp_diff_summary = {
                "base_size": len(winner_dbzp),
                "mod_size": len(mod_dbzp_bytes),
                "identical_bytes": eq,
                "identical_pct": round(eq * 100.0 / max(len(winner_dbzp), len(mod_dbzp_bytes), 1), 4),
            }

        # Disassemble hooks and code caves
        disasm_kind, disasm_path = detect_disassembler()
        print(f"[btbr_elf_diff] Disassembler backend: {disasm_kind} ({disasm_path or 'internal'})")

        disasm_out: List[str] = [
            f"# MIPS Disassembly of Hooks & Code Caves — {mod_elf.name} vs {winner_label} ({winner_elf.name})",
            f"# Disassembler: {disasm_kind} ({disasm_path or 'builtin-python'})",
            f"# Hooks detected: {len(hooks)} | Code caves detected: {len(caves)}",
            "",
        ]

        if hooks:
            disasm_out.append("========================================================================")
            disasm_out.append("INJECTED BRANCH / JUMP HOOKS IN .text")
            disasm_out.append("========================================================================")
            for idx, h in enumerate(hooks[:250], 1):
                ctx_lo = max(winner_elf.text_range()[0], h.pc - 8)
                ctx_hi = h.pc + 16
                raw = mod_elf.read_vaddr(ctx_lo, ctx_hi - ctx_lo)
                disasm_out.append(
                    f"\n[Hook #{idx:03d}] PC=0x{h.pc:08X} ({h.source_symbol}) -> "
                    f"{h.mnemonic} 0x{h.target_va:08X} "
                    f"(old=0x{h.old_word:08X} new=0x{h.new_word:08X}, outside_base_text={h.target_outside_base_text})"
                )
                disasm_out.extend(disassemble_elf_range(disasm_kind, disasm_path, mod_elf_file, ctx_lo, ctx_hi, raw))

        if caves:
            disasm_out.append("\n========================================================================")
            disasm_out.append("DISCOVERED CODE CAVES")
            disasm_out.append("========================================================================")
            for idx, c in enumerate(caves[:150], 1):
                callers_str = ", ".join(f"{x['symbol']}@{x['pc']}({x['insn']})" for x in c.callers[:8])
                if c.end_va <= c.start_va:
                    disasm_out.append(
                        f"\n[Code Cave #{idx:03d}] 0x{c.start_va:08X} (external overlay / RAM target, section={c.section})"
                    )
                    disasm_out.append(f"  Callers ({len(c.callers)}): {callers_str}")
                    disasm_out.append("  (Address lies outside main ELF PT_LOAD; inspect overlay binary e.g. BIN/DBZP.BIN or BIN/DBZ4.BIN)")
                    continue
                raw = mod_elf.read_vaddr(c.start_va, c.end_va - c.start_va)
                disasm_out.append(
                    f"\n[Code Cave #{idx:03d}] 0x{c.start_va:08X}..0x{c.end_va:08X} "
                    f"({c.end_va - c.start_va} bytes, section={c.section})"
                )
                disasm_out.append(f"  Callers ({len(c.callers)}): {callers_str}")
                disasm_out.extend(disassemble_elf_range(disasm_kind, disasm_path, mod_elf_file, c.start_va, c.end_va, raw))

        (out_dir / "code_caves_disasm.txt").write_text("\n".join(disasm_out) + "\n", encoding="utf-8")

        # Save structured JSON for automated porting scripts
        json_payload = {
            "mod_source": str(mod_path),
            "mod_elf": {"name": mod_elf.name, "size": mod_elf.size, "sha1": mod_elf.sha1, "entry": f"0x{mod_elf.entry:08X}"},
            "detected_base": winner_label,
            "comparisons": comparisons,
            "dbzp_diff": dbzp_diff_summary,
            "diff_blocks_count": len(blocks),
            "diff_blocks": [
                {
                    "start_va": f"0x{b.start_va:08X}",
                    "end_va": f"0x{b.end_va:08X}",
                    "size": b.size,
                    "section": b.section,
                    "symbol": b.symbol,
                    "kind": b.kind,
                }
                for b in blocks[:500]
            ],
            "hooks": [
                {
                    "pc": f"0x{h.pc:08X}",
                    "mnemonic": h.mnemonic,
                    "target_va": f"0x{h.target_va:08X}",
                    "source_symbol": h.source_symbol,
                    "outside_base_text": h.target_outside_base_text,
                    "old_word": f"0x{h.old_word:08X}",
                    "new_word": f"0x{h.new_word:08X}",
                }
                for h in hooks
            ],
            "code_caves": [
                {
                    "start_va": f"0x{c.start_va:08X}",
                    "end_va": f"0x{c.end_va:08X}",
                    "size": c.end_va - c.start_va,
                    "section": c.section,
                    "callers": c.callers,
                }
                for c in caves
            ],
            "mod_afs": [a.__dict__ for a in mod_afs],
            "base_afs": [a.__dict__ for a in winner_afs],
            "beta5_tables": mod_beta5_tables,
        }
        (out_dir / "hooks_and_caves.json").write_text(json.dumps(json_payload, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

        # Build human-readable SUMMARY.md
        md: List[str] = [
            f"# Auditoria Binária ELF + AFS — `{mod_path.name}`",
            "",
            "## 1. Inspeção ISO9660 & Executável Principal",
            f"- **Fonte analisada:** `{mod_path}`",
            f"- **Volume ID:** `{mod_disc.volume_id}`",
            f"- **Tamanho total:** `{mod_disc.total_size:,}` bytes ({format_size(mod_disc.total_size)})",
            f"- **Total de arquivos na ISO:** `{len(mod_disc.entries)}`",
            f"- **ELF principal:** `{mod_elf.name}` (`{mod_elf.size:,}` bytes, Entry `0x{mod_elf.entry:08X}`, SHA-1 `{mod_elf.sha1}`)",
            f"- **Overlay de Menus (`{mod_dbzp.path if mod_dbzp else 'BIN/DBZP.BIN'}`):** `{format_size(mod_dbzp.size) if mod_dbzp else 'ausente'}` | **Índice/Patch (`{mod_dbz4.path if mod_dbz4 else 'BIN/DBZ4.BIN'}`):** `{format_size(mod_dbz4.size) if mod_dbz4 else 'ausente'}`",
            f"- **SYSTEM.CNF BOOT2:** `{mod_cnf.get('BOOT2', '(não encontrado)')}`",
            f"- **Árvore completa:** ver `iso_tree.txt`",
            "",
            "## 2. Identificação da Árvore-Mãe (BT3 vs BT4)",
            f"- **Base real identificada:** **`{winner_label}` (`{winner_elf.name}`)**",
            "",
            "| Base | ELF Base | Bytes Carregados (Base / Mod) | Bytes Idênticos | % Idêntico (Global) | % Idêntico (Sobreposição) |",
            "|---|---|---:|---:|---:|---:|",
        ]
        for label, comp in comparisons.items():
            md.append(
                f"| **{label}** | `{comp['base_name']}` | {comp['base_loaded_bytes']:,} / {comp['mod_loaded_bytes']:,} | "
                f"{comp['identical_bytes']:,} | **{comp['overall_identical_pct']:.4f}%** | {comp['overlap_identical_pct']:.4f}% |"
            )

        for label, comp in comparisons.items():
            md.extend([
                "",
                f"### Comparação seção por seção vs {label} (`{comp['base_name']}`)",
                "| Seção | Endereço MIPS | Tamanho Base | Bytes Idênticos | Bytes Alterados | % Idêntico |",
                "|---|---|---:|---:|---:|---:|",
            ])
            for s in comp["sections"]:
                if s["section"] in (".text", ".rodata", ".data", ".sdata", ".vutext", ".vudata") or s["base_size"] >= 4096:
                    md.append(
                        f"| `{s['section']}` | `{s['vaddr']}` | {s['base_size']:,} | "
                        f"{s['identical_bytes']:,} | {s['changed_bytes']:,} | **{s['identical_pct']:.4f}%** |"
                    )

        if dbzp_diff_summary:
            md.extend([
                "",
                f"### Overlay de Menus (`{mod_dbzp.path if mod_dbzp else 'BIN/DBZP.BIN'}`) vs {winner_label} (`BIN/DBZP.BIN`)",
                f"- Base: `{dbzp_diff_summary['base_size']:,}` bytes | Mod: `{dbzp_diff_summary['mod_size']:,}` bytes | "
                f"Idênticos: **{dbzp_diff_summary['identical_pct']:.4f}%** ({dbzp_diff_summary['identical_bytes']:,} bytes)",
            ])

        if mod_beta5_tables:
            md.extend([
                "",
                "### Contagens Reais de Tabelas da Beta 5 (`PAK3BR1/3/4` + `ChrTblFile`)",
                f"- **Slots de Personagens (`ChrTblFile`):** `{mod_beta5_tables['chrtbl_slots']}` (BT3 base: 161)",
                f"- **Personagens com modelos `.PAK` (`0xFC`) populados:** `{mod_beta5_tables['populated_chars_total']}` "
                f"(`{mod_beta5_tables['populated_chars_pak3br3']}` em `PAK3BR3` [{mod_beta5_tables['model_paks_pak3br3']} PAKs] + "
                f"`{mod_beta5_tables['populated_chars_pak3br4']}` em `PAK3BR4` [{mod_beta5_tables['model_paks_pak3br4']} PAKs])",
                f"- **Máximo de trajes por personagem:** `{mod_beta5_tables['max_costumes_per_char']}` (BT3 base: 4)",
                f"- **Arquivos de estágios/mapas (`0x19` >= 512 KB):** `{mod_beta5_tables['stage_pak_count']}` "
                f"(maior mapa: `{format_size(mod_beta5_tables['max_stage_pak_bytes'])}` / `{mod_beta5_tables['max_stage_pak_bytes']:,}` B; BT3 base: 74)",
                f"- **Músicas BGM (`ADX` em `PAK3BR1`):** `{mod_beta5_tables['bgm_adx_count']}` (BT3 base: ~80)",
            ])

        md.extend([
            "",
            f"## 3. Mapeamento Cirúrgico de Hooks e Code Caves MIPS (vs {winner_label})",
            f"- **Blocos contíguos alterados/novos:** `{len(blocks)}`",
            f"- **Instruções de desvio/hook injetadas (`j`/`jal`/`beq`/`bne`):** `{len(hooks)}`",
            f"- **Code caves descobertos:** `{len(caves)}`",
            f"- **Disassembly completo (`{disasm_kind}`):** ver `code_caves_disasm.txt`",
            "",
            "### Top 30 Blocos Alterados (por tamanho)",
            "| Endereço MIPS | Tamanho | Tipo | Seção | Função C / Símbolo |",
            "|---|---:|---|---|---|",
        ])
        for b in sorted(blocks, key=lambda x: x.size, reverse=True)[:30]:
            md.append(f"| `0x{b.start_va:08X}..0x{b.end_va:08X}` | {b.size:,} B | `{b.kind}` | `{b.section}` | `{b.symbol}` |")

        if hooks:
            md.extend([
                "",
                "### Top 40 Hooks de Desvio Injetados",
                "| PC (MIPS) | Função C Afetada | Instrução | Destino | Fora do `.text` Base? |",
                "|---|---|---|---|---|",
            ])
            for h in hooks[:40]:
                md.append(
                    f"| `0x{h.pc:08X}` | `{h.source_symbol}` | `{h.mnemonic}` | `0x{h.target_va:08X}` | "
                    f"{'Sim (Code Cave)' if h.target_outside_base_text else 'Não'} |"
                )

        if caves:
            md.extend([
                "",
                "### Code Caves Descobertos",
                "| Endereço MIPS | Tamanho | Seção | Chamadores (Hooks) |",
                "|---|---:|---|---|",
            ])
            for c in caves[:40]:
                callers_md = ", ".join(f"`{x['symbol']}` (`{x['pc']}`)" for x in c.callers[:4])
                if len(c.callers) > 4:
                    callers_md += f" (+{len(c.callers) - 4})"
                md.append(f"| `0x{c.start_va:08X}..0x{c.end_va:08X}` | {c.end_va - c.start_va:,} B | `{c.section}` | {callers_md} |")

        md.extend([
            "",
            f"## 4. Auditoria de Tabelas AFS / Slots (Mod vs {winner_label})",
            "",
            "### Arquivos AFS no Mod",
            "| Arquivo AFS | Tamanho | Formato | Total Slots | Slots Não-Vazios | Payload Total | Diretório Nomes? |",
            "|---|---:|---|---:|---:|---:|---|",
        ])
        for a in mod_afs:
            md.append(
                f"| `{a.path}` | {format_size(a.file_size)} | `{a.format_kind}` | "
                f"{a.entry_count:,} | {a.non_empty_entries:,} | {format_size(a.total_payload_bytes)} | "
                f"{'Sim' if a.has_filename_dir else 'Não'} |"
            )

        md.extend([
            "",
            f"### Arquivos AFS na Base (`{winner_label}`)",
            "| Arquivo AFS | Tamanho | Formato | Total Slots | Slots Não-Vazios | Payload Total |",
            "|---|---:|---|---:|---:|---:|",
        ])
        for a in winner_afs:
            md.append(
                f"| `{a.path}` | {format_size(a.file_size)} | `{a.format_kind}` | "
                f"{a.entry_count:,} | {a.non_empty_entries:,} | {format_size(a.total_payload_bytes)} |"
            )

        mod_total_slots = sum(a.entry_count for a in mod_afs if a.valid_afs)
        base_total_slots = sum(a.entry_count for a in winner_afs if a.valid_afs)
        md.extend([
            "",
            f"- **Total de slots AFS (Mod vs {winner_label}):** `{mod_total_slots:,}` vs `{base_total_slots:,}` (delta `{mod_total_slots - base_total_slots:+,}`)",
            "",
            "## 5. Próximo Passo para Port em C (`port/src/btbr_patches.c`)",
            "- Conferir os code caves em `code_caves_disasm.txt` e portar cada função/tabela alterada para os hooks de `port/include/btbr_patches.h` e `port/src/btbr_patches.c`.",
            "- Ajustar `BTBR_MAX_CHARS`, `BTBR_MAX_STAGES`, `BTBR_MAX_BGM` e `BTBR_MAX_COSTUMES` conforme as tabelas reais extraídas.",
            "",
        ])

        summary_path = out_dir / "SUMMARY.md"
        summary_path.write_text("\n".join(md), encoding="utf-8")
        print(f"[btbr_elf_diff] Report written to {summary_path}")
        return 0


def main() -> int:
    ap = argparse.ArgumentParser(
        description="Automated PS2 ISO9660 / ELF / AFS binary auditor & MIPS hook/code-cave differ for DBSBT: Versão Brasileira (Beta 5)."
    )
    ap.add_argument("--mod-iso", required=True, type=pathlib.Path, help="Path to Beta 5 mod PS2 ISO (or extracted disc/ folder)")
    ap.add_argument("--bt3-iso", type=pathlib.Path, default=None, help="Path to reference BT3 USA PS2 ISO (or extracted disc/ folder)")
    ap.add_argument("--bt4-iso", type=pathlib.Path, default=None, help="Path to reference BT4 PS2 ISO (or extracted disc/ folder)")
    ap.add_argument("--out", required=True, type=pathlib.Path, help="Output directory for audit reports (e.g., reports/btbr_beta5_audit/)")
    args = ap.parse_args()

    if args.bt3_iso is None and args.bt4_iso is None:
        ap.error("Provide at least one reference base: --bt3-iso and/or --bt4-iso.")

    return run_audit(args.mod_iso, args.bt3_iso, args.bt4_iso, args.out)


if __name__ == "__main__":
    sys.exit(main())

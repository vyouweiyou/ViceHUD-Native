import os
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
LLVM_BIN = Path(os.environ.get("LLVM_MINGW_BIN", r"E:\PS5\Toolchain\llvm-mingw-20261215-ucrt-x86_64\bin"))
CC = str(LLVM_BIN / "clang.exe")
LD = str(LLVM_BIN / "ld.lld.exe")
OC = str(LLVM_BIN / "llvm-objcopy.exe")

out_dir = ROOT / "build-ps5"
out_dir.mkdir(parents=True, exist_ok=True)


def build_bin(tag: str, src: Path, entry: str, base_va: int, defs: list[str], max_size: int) -> bytes:
    ld_path = out_dir / f"{tag}.ld"
    ld_path.write_text(
        f"ENTRY({entry})\n"
        f"SECTIONS {{\n"
        f"    . = {base_va:#x};\n"
        f"    .text : {{\n"
        f"        *(.text.entry)\n"
        f"        *(.text*)\n"
        f"        . = ALIGN(8);\n"
        f"        *(.rodata*)\n"
        f"    }}\n"
        f"    /DISCARD/ : {{ *(.eh_frame*) *(.comment*) *(.note*) *(.bss*) *(.data*) }}\n"
        f"}}\n",
        encoding="utf-8",
    )
    obj = out_dir / f"{tag}.o"
    elf = out_dir / f"{tag}.elf"
    binf = out_dir / f"{tag}.bin"
    cmd = [
        CC, "-target", "x86_64-unknown-none-elf", "-Oz",
        "-fno-pic", "-fno-pie", "-fno-stack-protector", "-mno-red-zone", "-ffreestanding",
        "-fno-asynchronous-unwind-tables", "-fmerge-all-constants",
        "-I", str(ROOT / "ps5"),
    ] + [f"-D{d}" for d in defs] + ["-c", str(src), "-o", str(obj)]
    subprocess.check_call(cmd)
    subprocess.check_call([LD, "-T", str(ld_path), str(obj), "-o", str(elf)])
    subprocess.check_call([OC, "-O", "binary", str(elf), str(binf)])
    data = binf.read_bytes()
    assert len(data) <= max_size, f"{tag} too big: {len(data)} > {max_size}"
    print(f"  {tag:22s}: {len(data):5d} / {max_size:5d} bytes ({max_size - len(data)} free)")
    return data


def fmt_array(name: str, data: bytes) -> list[str]:
    lines = [f"constexpr uint8_t {name}[{len(data)}] = {{"]
    for i in range(0, len(data), 16):
        chunk = ", ".join(f"0x{b:02x}" for b in data[i:i+16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return lines


def main() -> None:
    print("Building dual-version in-process stubs (01.002.001 + 01.003.001)...")
    # 1. Bottom subtitle bridge stubs (sub_stub.c)
    sub_02 = build_bin(
        "sub_stub_01002001", ROOT / "ps5/sub_stub.c", "hook_entry", 0x08a0fea0,
        [
            'ADDR_NATIVE_LOCK_ASM="0x00401050"',
            "ADDR_SUB_ADD=0x01246d90ULL",
            "ADDR_SUB_MGR_PTR=0x0d172590ULL",
            "ADDR_GAME_TIME_MS=0x0eb99610ULL",
        ],
        0x400,
    )
    sub_03 = build_bin(
        "sub_stub_01003001", ROOT / "ps5/sub_stub.c", "hook_entry", 0x06054a20,
        [
            'ADDR_NATIVE_LOCK_ASM="0x00401040"',
            "ADDR_SUB_ADD=0x037cad00ULL",
            "ADDR_SUB_MGR_PTR=0x0d08dd30ULL",
            "ADDR_GAME_TIME_MS=0x0eab5d30ULL",
        ],
        0x400,
    )
    sub_hdr = [
        "// Auto-generated from ps5/sub_stub.c — Dual-Version (01.002.001 + 01.003.001) Subtitle Stubs",
        "#pragma once",
        "#include <cstddef>",
        "#include <cstdint>",
        "constexpr uint32_t kSubStubMailboxOffset = 0x400u;",
    ] + fmt_array("kSubStub01002001Bytes", sub_02) + fmt_array("kSubStub01003001Bytes", sub_03)
    (ROOT / "ps5/sub_stub_bin.h").write_text("\n".join(sub_hdr) + "\n", encoding="utf-8")

    # 2. Generic GFx microkernel stubs (card_stub.c)
    card_02 = build_bin(
        "card_stub_01002001", ROOT / "ps5/card_stub.c", "acq_entry", 0x050c6f00,
        [
            "GAME_UI_GET_MEMBER=0x02149810ULL",
            "GAME_UI_SET_MEMBER=0x0214c170ULL",
            "GAME_UI_CREATE_OBJECT=0x0214f9b0ULL",
            "GAME_UI_INVOKE_METHOD=0x021516d0ULL",
            "GAME_UI_FIND_OBJECT=0x091df110ULL",
            "GAME_TIME_MS_ADDR=0x0eb99610ULL",
            "STUB_MBOX_ADDR=0x0e4d8000ULL",
            "STUB_STATE_ADDR=0x0e4dc000ULL",
        ],
        4832,
    )
    card_03 = build_bin(
        "card_stub_01003001", ROOT / "ps5/card_stub.c", "acq_entry", 0x05a6a240,
        [
            "GAME_UI_GET_MEMBER=0x00735fd0ULL",
            "GAME_UI_SET_MEMBER=0x0226a0c0ULL",
            "GAME_UI_CREATE_OBJECT=0x0227b2b0ULL",
            "GAME_UI_INVOKE_METHOD=0x0279d040ULL",
            "GAME_UI_FIND_OBJECT=0x09143eb0ULL",
            "GAME_TIME_MS_ADDR=0x0eab5d30ULL",
            "STUB_MBOX_ADDR=0x0e3f4000ULL",
            "STUB_STATE_ADDR=0x0e3f8000ULL",
        ],
        7500,
    )
    card_hdr = [
        "// Auto-generated from ps5/card_stub.c — Dual-Version (01.002.001 + 01.003.001) Generic GFx Microkernel",
        "#pragma once",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "gfx_protocol.h"',
    ] + fmt_array("kCardStub01002001Bytes", card_02) + fmt_array("kCardStub01003001Bytes", card_03)
    (ROOT / "ps5/card_stub_bin.h").write_text("\n".join(card_hdr) + "\n", encoding="utf-8")

    # 3. Gamepad scePadReadState hook stubs (pad_stub.c -> CAVE_SUB + 0x2c0, max 320 B)
    pad_02 = build_bin(
        "pad_stub_01002001", ROOT / "ps5/pad_stub.c", "pad_entry", 0x08a0fea0 + 0x2c0,
        ["STUB_PAD_MBOX_ADDR=0x0e4da000ULL"],
        0x140,
    )
    pad_03 = build_bin(
        "pad_stub_01003001", ROOT / "ps5/pad_stub.c", "pad_entry", 0x06054a20 + 0x2c0,
        ["STUB_PAD_MBOX_ADDR=0x0e3f6000ULL"],
        0x140,
    )
    pad_hdr = [
        "// Auto-generated from ps5/pad_stub.c — Dual-Version (01.002.001 + 01.003.001) Gamepad Hook Stubs",
        "#pragma once",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "gfx_protocol.h"',
    ] + fmt_array("kPadStub01002001Bytes", pad_02) + fmt_array("kPadStub01003001Bytes", pad_03)
    (ROOT / "ps5/pad_stub_bin.h").write_text("\n".join(pad_hdr) + "\n", encoding="utf-8")
    print("Generated ps5/sub_stub_bin.h, ps5/card_stub_bin.h, and ps5/pad_stub_bin.h successfully.")


if __name__ == "__main__":
    main()

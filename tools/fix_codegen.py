"""Retail Driver SF only. Fail closed if codegen changes the operands."""
from pathlib import Path

root = Path(__file__).resolve().parents[1] / "app" / "generated"
trap = b'REX_UNIMPLEMENTED(0x82649C6C, "vmaxuw");'
marker = b"// Driver SF 82649C6C: vmaxuw"
replacement = marker + b"""
    for (unsigned lane = 0; lane < 4; ++lane) {
        const auto a = ctx.v13.u32[lane];
        const auto b = ctx.v0.u32[lane];
        ctx.v12.u32[lane] = a > b ? a : b;
    }"""
hits = count = 0
for path in root.glob("renut_recomp.*.cpp"):
    data = path.read_bytes()
    count += data.count(b"DEFINE_REX_FUNC(")
    if trap in data:
        if b"// vmaxuw v12,v13,v0" not in data.split(trap)[0][-100:]:
            raise RuntimeError("Unexpected operands")
        data = data.replace(b"// UNIMPLEMENTED: vmaxuw", b"").replace(trap, replacement)
        tmp = path.with_suffix(".tmp")
        tmp.write_bytes(data)
        tmp.replace(path)
    hits += data.count(marker)
    if b"REX_UNIMPLEMENTED(" in data:
        raise RuntimeError(f"Unimplemented instruction in {path}")
if hits != 1 or not count:
    raise RuntimeError(f"Check codegen version, found {hits} patches and {count} functions")
print(f"{count} functions, vmaxuw fixed, no REX_UNIMPLEMENTED calls")

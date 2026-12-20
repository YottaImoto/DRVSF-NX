#!/usr/bin/env python3
"""tools/import_reads.py (game-code idea 105) and its use in tools/reg_liveness.py: each export's reads from its
definition; unknown where the definition cannot be read; the liveness mask of an import call.
  python tools/tests/import_reads_test.py"""
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import import_reads as ir  # noqa: E402
import reg_liveness as rl  # noqa: E402

SRC = r'''
namespace rex::kernel::xboxkrnl {
u32 Two_entry(u32 a, ppc_ptr_t<X_KEVENT, int> b) { return a; }
void Floats_entry(float x, u32 y, double z) {}
u32 Nine_entry(u32 a, u32 b, u32 c, u32 d, u32 e, u32 f, u32 g, u32 h, u32 i) { return 0; }
void None_entry() {}
void Twice_entry(u32 a) {}
void Twice_entry(u32 a, u32 b) {}
static bool Same(PPCContext* ctx) { return ctx && current() == ctx; }
void Helper_raw(PPCContext& ctx, uint8_t* base) { if (Same(&ctx)) ctx.r3.u64 = ctx.r13.u64 + ctx.r4.u32; }
}
REX_EXPORT(__imp__Two, rex::kernel::xboxkrnl::Two_entry)
REX_EXPORT(__imp__Floats, rex::kernel::xboxkrnl::Floats_entry)
REX_EXPORT(__imp__Nine, rex::kernel::xboxkrnl::Nine_entry)
REX_EXPORT(__imp__None, rex::kernel::xboxkrnl::None_entry)
REX_EXPORT(__imp__Twice, rex::kernel::xboxkrnl::Twice_entry)
REX_EXPORT(__imp__Missing, rex::kernel::xboxkrnl::Missing_entry)
REX_EXPORT_STUB(__imp__Stub)
REX_EXPORT_STUB_RETURN(__imp__StubRet, 0)
REX_HOOK_RAW(__imp__Raw) {
  rex::kernel::xboxkrnl::Helper_raw(ctx, base);
}
REX_HOOK_RAW(__imp__RawShim) {
  if (ctx.host_counters[PPCContext::kWaitGateSlot] == 1 && ctx.r7.u32 == 0) return;
  rex::ppc::HostToGuestFunction<RawShim_entry>(ctx, base);
}
u32 RawShim_entry(u32 handle, mapped_u32 out) { return 0; }
REX_HOOK_RAW(__imp__RawUnknown) {
  SomethingElse(ctx, base);
}
REX_HOOK_RAW(__imp__RawAlias) {
  auto& c = ctx;
  c.r5.u64 = 0;
}
'''


def main():
    bad = []
    with tempfile.TemporaryDirectory() as d:
        os.makedirs(os.path.join(d, 'sdk', 'src', 'kernel'))
        open(os.path.join(d, 'sdk', 'src', 'kernel', 'x.cpp'), 'w').write(SRC)
        got = ir.import_reads(d)
    want = {
        '__imp__Two': {'r3', 'r4'},  # (a template argument's comma is not a parameter's)
        '__imp__Floats': {'r3', 'f1', 'f2'},  # (integer and float ordinals apart, as GatherFunctionArgumentsFromTypes)
        '__imp__Nine': {'r3', 'r4', 'r5', 'r6', 'r7', 'r8', 'r9', 'r10', 'r1'},  # (the ninth from the stack at r1)
        '__imp__None': set(),
        '__imp__Twice': None,  # (two definitions of the entry: which one is not known)
        '__imp__Missing': None,
        '__imp__Stub': set(),
        '__imp__StubRet': set(),
        '__imp__Raw': {'r3', 'r4', 'r13'},  # (followed into its helper; the address test reads no register)
        '__imp__RawShim': {'r3', 'r4', 'r7'},  # (its own test, and the entry its shim fills; host words are no registers)
        '__imp__RawUnknown': None,
        '__imp__RawAlias': None,
    }
    for name, regs in want.items():
        g = got.get(name, 'absent')
        if (None if g is None else set(g) if g != 'absent' else g) != regs:
            bad.append('%s: %s, not %s' % (name, g, regs))
    # The liveness mask: the reads plus the non-volatile registers; unknown and context-handling imports the old bound.
    m = rl.import_use('__imp__KeTlsGetValue')
    # (game-code idea 132: a pure import reads no r31)
    if (not rl.IMPORT_ARGS or m & rl.R(4) or m & rl.R(7) or m & rl.F(1) or not m & rl.R(3) or
            bool(m & rl.R(31)) == rl.PURE_IMPORT_ARGS):
        bad.append('KeTlsGetValue: %s' % rl.reg_names(m & (rl.IMPORT_VOLATILE | rl.R(31)))[:12])
    if rl.import_use('__imp__sprintf') != rl.HOOK_USE or rl.import_use('banjo_not_an_import') != rl.HOOK_USE:
        bad.append('a variadic import or a hook lost the old bound')
    if rl.import_use('__imp__RtlRaiseException') != rl.HOOK_USE or rl.import_use('__imp__ExCreateThread') != rl.HOOK_USE:
        bad.append('an import that captures or raises lost the old bound')
    # game-code idea 131: the pattern's false matches read their parameters (and the non-volatile registers)
    m = rl.import_use('__imp__KeRaiseIrqlToDpcLevel')
    if rl.CONTEXT_NAMES and (m == rl.HOOK_USE or m & rl.R(5) or bool(m & rl.R(31)) == rl.PURE_IMPORT_ARGS):
        bad.append('idea 131: KeRaiseIrqlToDpcLevel reads %s' % rl.reg_names(m & (rl.IMPORT_VOLATILE | rl.R(31)))[:12])
    if rl.context_import('__imp__ExCreateThread') is not True or rl.context_import('__imp__RtlCaptureContext') is not True:
        bad.append('idea 131: a context-handling import left the old bound')
    # game-code idea 132: an import that can run guest code (an alertable wait) still reads the non-volatile ones
    m = rl.import_use('__imp__KeWaitForSingleObject')
    if m == rl.HOOK_USE or not m & rl.R(31) or not m & rl.F(31) or not m & rl.V(127):
        bad.append('idea 132: KeWaitForSingleObject lost its non-volatile reads')
    if ('KeDelayExecutionThread' in rl.PURE_IMPORTS or 'NtWaitForSingleObjectEx' in rl.PURE_IMPORTS or
            'RtlRaiseException' in rl.PURE_IMPORTS):
        bad.append('idea 132: a wait or a raise is in the pure list')
    if "node.hook = (node.hook or 0) | import_use(name)" not in open(os.path.join(ROOT, 'tools', 'reg_liveness.py'),
                                                                   encoding='utf-8').read():
        bad.append('the named-call parse does not take the import mask')
    # Game-code idea 107: the hooks of guest functions.
    hooks_src = r'''
template <int N> void StateHook(u32 device, u32 value) {}
u32 AddRef_hook(u32 resource) { return 0; }
void Shared_fn(u32 a, float b) {}
BANJO_RENUT_HOOK(sub_82000010, AddRef_hook);
BANJO_RENUT_HOOK(sub_82000020, StateHook<10>);  // (a template's instance)
BANJO_RENUT_HOOK_RAW(sub_82000030) {
  ctx.r3.u64 = ctx.r5.u32;
}
BANJO_RENUT_HOOK_SHARED(sub_82000040, Shared_fn);
REX_HOOK_RAW(sub_82000040) {
  BANJO_RENUT_YIELD_SHARED(sub_82000040)
  __imp__sub_82000040(ctx, base);
}
REX_HOOK_RAW(sub_82000050) {
  BANJO_RENUT_YIELD(sub_82000050)
  ctx.r4.u64 = 0;
}
REX_HOOK_RAW(sub_82000060) {
  Unseen(ctx, base);
}
BANJO_RENUT_HOOK(sub_82000070, AddRef_hook);
SOME_OTHER_HOOK(sub_82000070, Something);
BANJO_RENUT_UNHOOKED_HOOK(sub_82000080, AddRef_hook);
'''
    with tempfile.TemporaryDirectory() as d:
        os.makedirs(os.path.join(d, 'app', 'src'))
        open(os.path.join(d, 'app', 'src', 'h.cpp'), 'w').write(hooks_src)
        hooks = ir.hook_reads(d)
    hwant = {
        0x82000010: ({'r3'}, {0x82000010}),            # the typed hook's parameter, and the original (Renut off)
        0x82000020: ({'r3', 'r4'}, {0x82000020}),
        0x82000030: ({'r3', 'r5'}, {0x82000030}),
        0x82000040: ({'r3', 'f1'}, {0x82000040}),      # Renut's shared side, and the original it calls
        0x82000050: ({'r4'}, {0x82000050}),            # (YIELD: the original)
        0x82000060: None,                              # (ctx handed on unseen)
        0x82000070: None,                              # (another hook form names it)
    }
    for a, w in hwant.items():
        g = hooks.get(a, 'absent')
        g = None if g is None else (set(g[0]), set(g[1])) if g != 'absent' else g
        if g != w:
            bad.append('hook %08X: %s, not %s' % (a, g, w))
    if 0x82000080 in hooks:
        bad.append('an UNHOOKED form counted as a hook')
    # The liveness mask of a hooked call: its reads, its originals' upward-exposed reads, the non-volatile registers.
    rl._hook_known = {0x82000010: ((rl.HOOK_USE & ~rl.IMPORT_VOLATILE) | rl.R(3), (0x82000010,))}
    m = rl.hook_mask(0x82000010, {0x82000010: rl.R(6)}, rl.HOOK_USE)
    if not (m & rl.R(3) and m & rl.R(6) and m & rl.R(31)) or m & rl.R(7):
        bad.append('hook mask: %s' % rl.reg_names(m & (rl.IMPORT_VOLATILE | rl.R(31))))
    if rl.hook_mask(0x82000099, {}, rl.HOOK_USE) != rl.HOOK_USE:
        bad.append('an unknown hook lost the old bound')
    if rl.hook_mask(0x82000010, {}, rl.HOOK_USE) & rl.R(7) == 0:
        bad.append('a hook whose original is not parsed is not taken as reading everything')
    rl._hook_known = None
    text = open(os.path.join(ROOT, 'tools', 'reg_liveness.py'), encoding='utf-8').read()
    # (one place decides for every site since game-code idea 271: callee_use; the other is the functions' own upward-exposed reads)
    if text.count('hook_mask(callee, ue, hook_use[0])') != 4 or text.count('callee_use(callee, known') < 4 or 'else hook_use[0]' in text:
        bad.append('a hooked call site does not take the hook mask')
    # Ideas 96 / 108: the hand-written reach of the imports a member may call covers what their host code reads.
    import localize_native as ln
    real = ir.import_reads(ROOT)
    for name, (mention, _) in ln.IMPORT_REACH.items():
        got = real.get('__imp__' + name)
        if got is None or not {x for x in got if x[0] in 'rfv'} <= set(mention):
            bad.append('IMPORT_REACH %s %s does not cover %s' % (name, mention, got))
    if bad:
        sys.exit('FAIL: ' + '; '.join(bad))
    print('import_reads_test: OK (%d exports, %d hooks, %d listed imports)' % (len(want), len(hwant),
                                                                               len(ln.IMPORT_REACH)))


if __name__ == '__main__':
    main()

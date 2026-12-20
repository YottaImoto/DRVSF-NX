"""Game-code idea 16 (tools/gen_card_runs.py): which generated functions take store-card runs, how their statements
are wrapped, and that --restore gives the text back.

    python tools/tests/gen_card_runs_test.py
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import gen_card_runs as g  # noqa: E402

SRC = '''// header
DEFINE_REX_FUNC(sub_82000000) {
\tREX_FUNC_PROLOGUE();
\tPPCRegister r11{};
\t// stw r3,0(r31)
\tREX_STORE_D_U32_C(ctx.r31.u32, 0, ctx.r3.u32);
\t// stw r4,4(r31)
\tREX_STORE_D_U32_C(ctx.r31.u32, 4, ctx.r4.u32);
\t// bl 0x82000100
\tsub_82000100(ctx, base);
\tif (cr6.eq) return;
loc_82000020:
\tif (REX_PROMOTED_IS(ctr.u32, 0x82000200u)) [[likely]] { REX_PROMOTED_CALL(0x82000200, sub_82000200); sub_82000200(ctx, base); } else { REX_CALL_INDIRECT_FUNC_AT(0x82000000, 1, ctr.u32); }
\tREX_GUEST_LWSYNC();
\treturn;
}

DEFINE_REX_FUNC(sub_82000300) {
\tREX_FUNC_PROLOGUE();
\tREX_STORE_D_U32_C(ctx.r31.u32, 0, ctx.r3.u32);
\treturn;
}

DEFINE_REX_FUNC(sub_82000400) {
\tREX_FUNC_PROLOGUE();
\tREX_STORE_D_U32_C(ctx.r31.u32, 0, ctx.r3.u32);
\tREX_STORE_D_U32_C(ctx.r31.u32, 4, ctx.r3.u32);
\tctx.r3.u64 = 1 + somefunc(sub_82000100(ctx, base));
\treturn;
}

static inline void inl_sub_82000600(PPCContext& __restrict ctx, uint8_t* base) {
	REX_FUNC_PROLOGUE();
	REX_STORE_D_U32_C(ctx.r3.u32, 0, ctx.r4.u32);
	REX_STORE_D_U32_C(ctx.r3.u32, 4, ctx.r4.u32);
	return;
}

DEFINE_REX_FUNC(sub_82000500) {
\tREX_FUNC_PROLOGUE();
\tREX_STORE_D_U32_C(ctx.r31.u32, 0, ctx.r3.u32);
\tREX_MM_STORE_U32_C(ctx.r30.u32, 0);
\treturn;
}
'''


def main():
    lines = SRC.split('\n')
    out, runs, left = g.rewrite(lines)
    text = '\n'.join(out)
    bad = []
    if runs != 2 or left != 1:
        bad.append('runs %d, left %d (wanted 2 (a leaf copy too: idea 85), 1: one store only; a call inside an expression; MMIO skipped)' % (runs, left))
    for want in ('\t{ REX_CARD_FLUSH_G(); sub_82000100(ctx, base); }',
                 '\tif (cr6.eq) { REX_CARD_FLUSH_G(); return; }',
                 '{ REX_CARD_FLUSH_G(); sub_82000200(ctx, base); }',
                 'else { { REX_CARD_FLUSH_G(); REX_CALL_INDIRECT_FUNC_AT(0x82000000, 1, ctr.u32); } }',
                 '\t{ REX_CARD_FLUSH_G(); REX_GUEST_LWSYNC(); }',
                 '\tREX_CARD_RUN_DECL_G' + g.MARK,
                 '#pragma push_macro("REX_CARD")' + g.MARK, '#pragma pop_macro("REX_CARD")' + g.MARK,
                 '#define REX_CARD(ea) REX_CARD_RUN_G(ea)' + g.MARK):
        if want not in text:
            bad.append('missing: ' + want)
    # the functions left alone are byte for byte as they were
    for name in ('sub_82000300', 'sub_82000400', 'sub_82000500'):
        a = SRC[SRC.index('DEFINE_REX_FUNC(%s)' % name):]
        a = a[:a.index('\n}\n') + 3]
        if a not in text:
            bad.append('%s changed' % name)
    back = '\n'.join(g.restore(out))
    if back != SRC:
        bad.append('--restore does not give the text back')
    again, r2, _ = g.rewrite(g.restore(out))
    if again != out or r2 != 2:
        bad.append('a second run differs')
    # game-code idea 141: an import of idea 140's list is no flush point; a release still is
    if g.NO_FLUSH_IMPORTS_ON:
        tls = '	ctx.r3.u64 = 0; __imp__KeTlsGetValue(ctx, base);'
        rel = '	__imp__RtlLeaveCriticalSection(ctx, base);'
        if g.wrap_line(tls) != tls or 'REX_CARD_FLUSH_G' not in (g.wrap_line(rel) or ''):
            bad.append('idea 141: the import flush points')
        if g.syncing_imports(tls) or not g.syncing_imports(rel):
            bad.append('idea 141: the import sync rule')
    if bad:
        sys.exit('FAIL: ' + '; '.join(bad))
    print('gen_card_runs_test: OK')


if __name__ == '__main__':
    main()

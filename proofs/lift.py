"""Lower the small, audited C subset in the selected jets to Lean StateT.
Requires pycparser (BSD-3-Clause). See README.md for the trust boundary.
"""
import argparse
import hashlib
import re
from pathlib import Path

from pycparser import c_ast as c, c_generator, c_parser

HERE = Path(__file__).resolve().parent
OUT = HERE / "Jets" / "Lifted.lean"
GATES = ("levy", "lien", "turn", "skim", "skip", "murn", "roll", "reel", "skid")
WITH_GATE = {f"u3{kind}b_{arm}" for arm in GATES for kind in ("q", "w")}
WITH_GATE.update(("u3kb_spin", "u3wb_spin"))
SOURCES = {
    "b/sort": ["_quicksort", "_sort", "u3qb_sort", "u3wb_sort"],
    "b/spin": ["u3kb_spin", "u3wb_spin"],
    "a/lth": ["u3qa_lth", "u3wa_lth"],
    "a/gte": ["u3qa_gte", "u3wa_gte"],
    "a/gth": ["u3qa_gth", "u3wa_gth", "u3ka_gth"],
    "a/lte": ["u3qa_lte", "u3wa_lte", "u3ka_lte"],
    "a/max": ["u3qa_max", "u3wa_max", "u3ka_max"],
    "a/min": ["u3qa_min", "u3wa_min", "u3ka_min"],
    **{f"b/{arm}": [f"u3qb_{arm}", f"u3wb_{arm}"] for arm in GATES},
    "b/find": ["u3qb_find", "u3wb_find"],
    "b/need": ["u3qb_need", "u3wb_need"],
    "b/lent": ["u3qb_lent", "u3wb_lent", "u3kb_lent"],
    "b/reap": ["u3qb_reap", "u3wb_reap"],
    "b/slag": ["u3qb_slag", "u3wb_slag"],
    "b/snag": ["u3qb_snag", "u3wb_snag"],
    "b/scag": ["u3qb_scag", "u3wb_scag"],
    "b/flop": ["u3qb_flop", "u3wb_flop", "u3kb_flop"],
    "b/zing": ["u3qb_zing", "u3wb_zing"],
    "b/weld": ["u3qb_weld", "u3wb_weld", "u3kb_weld"],
    "c/dor": ["_cqc_dor_atom", "u3qc_dor", "u3wc_dor"],
    "d/in_wyt": ["_wyt_in", "u3qdi_wyt", "u3wdi_wyt"],
    "d/in_tap": ["_tap_in", "u3qdi_tap", "u3wdi_tap", "u3kdi_tap"],
    "f/cell": ["u3qf_cell", "u3wf_cell"],
    "f/face": ["u3qf_face", "u3wf_face"],
    "f/core": ["u3qf_core", "u3wf_core"],
    "f/cons": ["u3qf_cons", "u3wf_cons"],
}
FUEL = WITH_GATE | {"u3qb_find", "u3wb_find", "u3qb_zing", "u3wb_zing", "u3qb_lent", "u3wb_lent", "u3kb_lent", "_wyt_in", "u3qdi_wyt", "u3wdi_wyt",
        "u3qb_flop", "u3wb_flop", "u3kb_flop", "u3qb_weld", "u3wb_weld", "u3kb_weld",
        "_tap_in", "u3qdi_tap", "u3wdi_tap", "u3kdi_tap"}
FUNCTIONS = {f for names in SOURCES.values() for f in names}
C = c_generator.CGenerator().visit


def require(test, node):
    if not test:
        raise ValueError(f"unsupported C at {node.coord}: {C(node)}")


def var(x):
    require(isinstance(x, c.ID), x)
    return "nul" if x.name == "u3_nul" else x.name


def mote(x):
    if C(x) == "1":
        return 1
    tag = var(x).removeprefix("c3__")
    require(C(x) == "c3__" + tag and tag in ("void", "cell", "core", "face"), x)
    header = (HERE.parent / "pkg/c3/motes.h").read_text()
    code = "c3_s4(" + ",".join(map(repr, tag)) + ")"
    require(re.search(rf"#\s*define\s+{var(x)}\s+{re.escape(code)}", header), x)
    return int.from_bytes(tag.encode(), "little")


def comparison(e):
    require(isinstance(e, c.BinaryOp), e)
    a, b = e.left, e.right
    if C(a) == "c3__void":
        require(e.op == "==", e)
        return f"({mote(a)} : Noun) = {var(b)}.val"
    if e.op == "&&":
        return f"{comparison(a)} ∧ {comparison(b)}"
    if e.op == "||":
        return f"{comparison(a)} ∨ {comparison(b)}"
    if e.op == "==" and C(a) == "c3n":
        require(isinstance(b, c.FuncCall) and var(b.name) in ("u3ud", "u3du"), b)
        x, = b.args.exprs
        return f"isAtom {var(x)} = {'false' if var(b.name) == 'u3ud' else 'true'}"
    op = {"==": "=", "!=": "≠", ">=": "≥", "<": "<", ">": ">"}[e.op]
    if C(a) in ("u3_nul", "0") and isinstance(b, c.ID):
        return f"(0 : Noun) {op} {var(b)}.val"

    def operand(x):
        if isinstance(x, c.FuncCall):
            require(var(x.name) in ("u3r_comp", "u3r_rift"), x)
            return f"(← {action(x)})"
        require(C(x) in ("-1", "0", "1"), x)
        return f"({C(x)} : Int)"

    return f"{operand(a)} {op} {operand(b)}"


def action(e):
    if isinstance(e, c.ID):
        if e.name == "c3__void":
            return f"pure (.atom {mote(e)} 0)"
        return "pure " + var(e)
    if isinstance(e, c.TernaryOp):
        return f"if {comparison(e.cond)} then {action(e.iftrue)} else {action(e.iffalse)}"
    require(isinstance(e, c.FuncCall), e)
    f, args = var(e.name), e.args.exprs
    if f == "u3m_bail":
        require(C(e) in ("u3m_bail(c3__fail)", "u3m_bail(c3__exit)"), e)
        return "failure"
    if f == "u3x_at":
        axis, core = args
        if var(axis) == "u3x_con_2":
            return f"u3h R (← u3t R (← u3t R {var(core)}))"
        require(var(axis) == "u3x_sam", e)
        return f"sample R {var(core)}"
    if f == "__":
        test, = args
        return f"pure (flag ({comparison(test)}))"
    if f == "u3nt":
        tag, x, y = args
        return f"trelM R {mote(tag)} ({action(x)}) ({action(y)})"
    if f == "u3nc":
        head, tail = args
        return f"consM R ({action(head)}) ({action(tail)})"
    if f == "u3r_rift":
        a, b, callback = args
        require(var(callback) == "_cqc_dor_atom", e)
        args = [a, b]
    if f in ("u3k", "u3z"):
        x, = args
        term = var(x) if isinstance(x, c.ID) else f"(← {action(x)})"
        return f"R.{f} {term}"
    require(f in FUNCTIONS or f in ("u3r_comp", "u3r_rift", "u3h", "u3t"), e)
    terms = [var(x) if isinstance(x, c.ID) else f"(← {action(x)})" for x in args]
    extra = (["slam"] if f in WITH_GATE else []) + (["fuel"] if f in FUEL else [])
    return " ".join([f, "R"] + extra + terms)


def pointer_assignment(x):
    """Track pro and the actual field pointers, including the selected lvalue."""
    lhs, rhs = x.lvalue, x.rvalue
    if isinstance(lhs, c.ID):
        require(var(lhs) == "lit", x)
        return f"let lit := {var(rhs)}"
    require(isinstance(lhs, c.UnaryOp) and lhs.op == "*", x)
    slot = var(lhs.expr)
    if isinstance(rhs, c.FuncCall) and var(rhs.name) == "u3i_defcons":
        head, tail = rhs.args.exprs
        for out in (head, tail):
            require(isinstance(out, c.UnaryOp) and out.op == "&", x)
        return f"let (pro, {var(head.expr)}, {var(tail.expr)}) ← defcons R pro {slot}"
    return f"let pro ← store pro {slot} (← {action(rhs)})"


def statements(xs, indent="  ", pointers=False):
    lines = []
    for i, x in enumerate(xs):
        if isinstance(x, c.Decl):
            require(C(x.type) == "u3_noun", x)
            if x.init is None:
                continue
            rhs = (" := " + var(x.init) if isinstance(x.init, c.ID)
                   else " ← " + action(x.init))
            stmt = "let " + x.name + rhs
        elif isinstance(x, c.Return):
            require(i == len(xs) - 1, x)
            if pointers:
                require(var(x.expr) == "pro", x)
                stmt = "publish R pro"
            else:
                stmt = action(x.expr)
        elif isinstance(x, c.Assignment):
            require(x.op == "=", x)
            stmt = (pointer_assignment(x) if pointers else
                    f"let {var(x.lvalue)} ← {action(x.rvalue)}")
        elif isinstance(x, c.FuncCall) and var(x.name) in ("u3x_cell", "u3x_trel"):
            src, *outputs = x.args.exprs
            for arg in outputs:
                require(isinstance(arg, c.UnaryOp) and arg.op == "&", arg)
            names = ", ".join(var(arg.expr) for arg in outputs)
            stmt = f"let ({names}) ← {var(x.name)} R {var(src)}"
        elif isinstance(x, c.FuncCall) and var(x.name) == "u3x_mean1":
            core, axis, out = x.args.exprs
            require(var(axis) == "u3x_con_sam" and out.op == "&", x)
            stmt = f"let {var(out.expr)} ← contextSample R {var(core)}"
        elif isinstance(x, c.FuncCall) and var(x.name) == "u3x_mean2":
            core, left, a, right, b = x.args.exprs
            require((var(left), var(right)) == ("u3x_sam_2", "u3x_sam_3")
                    and a.op == b.op == "&", x)
            stmt = (f"let ({var(a.expr)}, {var(b.expr)}) ← "
                    f"u3x_cell R (← sample R {var(core)})")
        elif isinstance(x, c.FuncCall) and var(x.name) == "u3z":
            stmt = action(x)
        elif isinstance(x, c.If):
            if x.iffalse is None:
                ret, = x.iftrue.block_items
                require(isinstance(ret, c.Return), x)
                val = action(ret.expr)
                if val == "pure nul":
                    val = "return nul"
                else:
                    require(val == "failure", x)
                    val = "return ← failure"
                lines.append(indent + f"if {comparison(x.cond)} then {val}")
                continue
            require(i == len(xs) - 1, x)
            lines.append(indent + "if " + comparison(x.cond) + " then")
            lines.append(statements(x.iftrue.block_items, indent + "  "))
            lines.append(indent + "else")
            branch = x.iffalse.block_items if isinstance(x.iffalse, c.Compound) else [x.iffalse]
            lines.append(statements(branch, indent + "  "))
            continue
        else:
            raise ValueError(C(x))
        lines.append(indent + stmt)
    return "\n".join(lines)


def expect(nodes, expected):
    """Match the entire control skeleton before specializing a loop."""
    for node, code in zip(nodes, expected, strict=True):
        require(re.sub(r"\s+", "", C(node)) == re.sub(r"\s+", "", code), node)


def counted(name, signature, body):
    """Lower a cat guard and a decreasing c3_w counter to Nat recursion.
    A post-decrement at zero in scag is dead on loop exit.
    """
    early = name in ("u3qb_slag", "u3qb_scag")
    guard, = body
    start = ""
    if early:
        expect([guard.cond, guard.iftrue], ["u3_nul == b", "{return u3_nul;}"])
        start = "  if 0 = b.val then return nul\n"
        guard = guard.iffalse
    expect([guard.cond, guard.iftrue], ["!_(u3a_is_cat(a))", "{return u3m_bail(c3__fail);}"])
    start += "  let .atom n 0 := a | failure\n"
    items = guard.iffalse.block_items
    fun = name.removeprefix("u3qb_") + "Loop"
    if name == "u3qb_scag":
        pro, lit, block, *finish = items
        count, hed, tel, i, t, loop = block.block_items
        expect([pro, lit, count, hed, tel, i, t, loop.cond],
               ["u3_noun pro", "u3_noun *lit = &pro", "c3_w len_w = (c3_w)a",
                "u3_noun *hed", "u3_noun *tel", "u3_noun i", "u3_noun t = b",
                "(len_w--) && (u3_nul != t)"])
        require(isinstance(loop, c.While), loop)
        return ("def scagFinish (pro : Draft) (lit : Slot) : Op H Ref := do\n"
                + statements(finish, pointers=True)
                + "\n\ndef scagLoop : Nat → Ref → Draft → Slot → Op H Ref\n"
                "  | 0, _, pro, lit => scagFinish R pro lit\n"
                "  | n+1, t, pro, lit => do\n    if (0 : Noun) ≠ t.val then\n"
                + statements(loop.stmt.block_items, "      ", pointers=True)
                + "\n      scagLoop n t pro lit\n    else scagFinish R pro lit\n\n"
                + signature + start + "  scagLoop R n b (.gap []) .pro")
    if name == "u3qb_reap":
        init, count, loop, ret = items
        expect([init, count, loop.cond, ret], ["u3_noun acc = u3_nul", "c3_w i_w = a",
                                               "i_w", "return acc;"])
        require(isinstance(loop, c.While), loop)
        step, dec = loop.stmt.block_items
        expect([dec], ["i_w--"])
        return ("def reapLoop : Nat → Ref → Ref → Op H Ref\n"
                "  | 0, _, acc => pure acc\n  | n+1, b, acc => do\n"
                + statements([step], "    ") + "\n    reapLoop n b acc\n\n"
                + signature + start + "  reapLoop R n b nul")
    count, loop, *finish = items
    require(isinstance(loop, c.While), loop)
    test, step, dec = loop.stmt.block_items
    expect([count, loop.cond, dec], ["c3_w len_w = a", "len_w", "len_w--"])
    return (f"def {fun} : Nat → Ref → Op H Ref\n  | 0, b => do\n"
            + statements(finish, "    ") + "\n  | n+1, b => do\n"
            + statements([test, step], "    ") + f"\n    {fun} n b\n\n"
            + signature + start + f"  {fun} R n b")


def measure(name, signature, params, body):
    if name == "u3qb_lent":
        count, loop, ret = body
        require(isinstance(loop, c.While), loop)
        step, inc = loop.stmt.block_items
        expect([count, inc, ret], ["c3_w len_w = 0", "len_w++", "return u3i_word(len_w);"])
        return ("def lentLoop : Nat → Ref → Nat → Op H Ref\n"
                "  | 0, _, _ => failure\n  | fuel+1, a, len_w => do\n"
                f"    if {comparison(loop.cond)} then\n"
                + statements([step], "      ") +
                "\n      lentLoop fuel a ((len_w + 1) % R.wordMod)\n"
                "    else R.u3i_word len_w\n\n" + signature + "  lentLoop R fuel a 0")
    if name == "_wyt_in":
        require(C(params.type.type) == "c3_w", params)
        test, = body
        expect([test.iftrue, *test.iffalse.block_items],
               ["{return 0;}", "u3_noun l_a", "u3_noun r_a",
                "u3x_trel(a, 0, &l_a, &r_a)", "return (1 + _wyt_in(l_a)) + _wyt_in(r_a);"])
        # Both recursive calls only read. The proof shows they preserve s.
        return ("def _wyt_in : Nat → Ref → Op H Nat\n"
                "  | 0, _ => failure\n  | fuel+1, a => do\n"
                f"    if {comparison(test.cond)} then pure 0 else\n"
                "      let (_, l_a, r_a) ← u3x_trel R a\n"
                "      pure ((1 + (← _wyt_in fuel l_a) + (← _wyt_in fuel r_a)) % R.wordMod)")
    expect(body, ["return u3i_word(_wyt_in(a));"])
    return signature + "  R.u3i_word (← _wyt_in R fuel a)"


def zing(signature, body):
    """The two inner loops have different effects. Only the first builds
    cells. The last list is checked and retained as a single suffix.
    """
    pro, lit, test, ret = body
    init_i, init_t, first, outer, block, last = test.iffalse.block_items
    hed, tel, elem, row, inner, step = outer.stmt.block_items
    check, walk = block.block_items
    expect([pro, lit, init_i, init_t, hed, tel, elem, row, check, ret],
           ["u3_noun pro", "u3_noun *lit = &pro", "u3_noun i", "u3_noun t = a",
            "u3_noun *hed", "u3_noun *tel", "u3_noun i_i", "u3_noun t_i = i",
            "u3_noun t_i = i", "return pro;"])
    require(all(isinstance(x, c.While) for x in [outer, inner, walk]), outer)
    return ("def zingCopy : Nat → Ref → Draft → Slot → Op H (Draft × Slot)\n"
            "  | 0, _, _, _ => failure\n  | fuel+1, t_i, pro, lit => do\n"
            f"    if {comparison(inner.cond)} then\n"
            + statements(inner.stmt.block_items, "      ", pointers=True)
            + "\n      zingCopy fuel t_i pro lit\n    else pure (pro, lit)\n\n"
            "def zingCheck : Nat → Ref → Op H Unit\n"
            "  | 0, _ => failure\n  | fuel+1, t_i => do\n"
            f"    if {comparison(walk.cond)} then\n"
            + statements(walk.stmt.block_items, "      ")
            + "\n      zingCheck fuel t_i\n    else pure ()\n\n"
            "def zingLoop (width : Nat) : Nat → Ref → Ref → Draft → Slot → Op H Ref\n"
            "  | 0, _, _, _, _ => failure\n  | fuel+1, i, t, pro, lit => do\n"
            f"    if {comparison(outer.cond)} then\n"
            "      let (pro, lit) ← zingCopy R width i pro lit\n"
            + statements([step], "      ")
            + "\n      zingLoop width fuel i t pro lit\n    else\n      zingCheck R width i\n"
            + statements([last, ret], "      ", pointers=True)
            + "\n\n" + signature + "  let pro := Draft.gap []\n  let lit := Slot.pro\n"
            f"  if {comparison(test.cond)} then\n"
            + statements([*test.iftrue.block_items, ret], "    ", pointers=True) + "\n  else\n"
            + statements([init_t, first], "    ")
            + "\n    zingLoop R fuel fuel i t pro lit")


def constructor(name, signature, body):
    if name == "u3qf_cons":
        p, q, branch, fallback = body
        expect([p, q, branch.cond],
               ["u3_noun p_vur", "u3_noun p_sed",
                "(c3y == u3r_p(vur, 1, &p_vur)) && (c3y == u3r_p(sed, 1, &p_sed))"])
        require(branch.iffalse is None, branch)
        ret, = branch.iftrue.block_items
        require(isinstance(ret, c.Return), ret)
        return (signature + "  if let some p_vur ← literal R vur then\n"
                "    if let some p_sed ← literal R sed then\n"
                + "      return ← " + action(ret.expr)
                + "\n" + statements([fallback]))
    if name == "u3qf_core":
        branch, = body
        guard, ret = branch.iffalse.block_items
        *decls, trel, cell, test = guard.block_items
        expect([*decls, trel, cell, test.cond, test.iftrue],
               [f"u3_noun {x}" for x in ("p_con", "q_con", "r_con", "hr_con", "tr_con")]
               + ["u3r_trel(con, &p_con, &q_con, &r_con)", "u3r_cell(r_con, &hr_con, &tr_con)",
                  "((c3y == u3du(hr_con)) && (u3_nul == u3h(hr_con))) && (u3_nul == u3t(hr_con))",
                  '{u3l_log("old core"); abort();}'])
        require(test.iffalse is None, test)
        return (signature + f"  if {comparison(branch.cond)} then\n"
                + statements(branch.iftrue.block_items, "    ") + "\n  else\n"
                "    let (_, _, r_con) ← u3x_trel R con\n"
                "    let (hr_con, _) ← u3x_cell R r_con\n"
                "    if hr_con.val = (0 ◃ 0) then failure else\n" + statements([ret], "      "))
    if name.startswith("u3wf_"):
        a, b, check = body
        expect([a, b, check.cond, check.iftrue], [f"u3_noun {a.name}", f"u3_noun {b.name}",
               f"c3n == u3r_mean2(cor, u3x_sam_2, &{a.name}, u3x_sam_3, &{b.name})",
               "{return u3m_bail(c3__fail);}"])
        return (signature + f"  let ({a.name}, {b.name}) ← u3x_cell R (← sample R cor)\n"
                + statements(check.iffalse.block_items))
    return signature + statements(body)


# These jets have identical traversal skeletons. Match the entire parsed
# body, including each gain, loss, break and cursor update, before using
# the corresponding shared translation in Jets/Gates.lean.
def gate_loop(name, block, signature):
    start = "u3j_gate_prep(&sit_u, u3k(b)); u3k(a); do {"
    end = "t = u3k(u3t(a)); u3z(a), a = t; } while (u3_nul != a);"
    site = "u3j_gate_lose(&sit_u); }"
    fields = "u3_noun *hed; u3_noun *tel;"
    locals_ = "u3_noun i; u3_noun t;"
    if name == "u3qb_skid":
        expect([block], [f"""{{ u3_noun l; u3_noun r; u3_noun *lef = &l; u3_noun *rig = &r;
            if (u3_nul != a) {{ {locals_} {fields} u3j_site sit_u;
            {start} i = u3k(u3k(u3h(a)));
            if (c3y == u3x_loob(u3j_gate_slam(&sit_u, i))) {{
              *lef = u3i_defcons(&hed, &tel); *hed = i; lef = tel;
            }} else {{
              *rig = u3i_defcons(&hed, &tel); *hed = i; rig = tel;
            }} {end} {site} *lef = u3_nul; *rig = u3_nul; return u3nc(l, r); }}"""])
        return signature + "  partitionList R slam fuel a b"
    if name in ("u3qb_roll", "u3qb_reel"):
        if name == "u3qb_roll":
            operation = "rollList"
            fold = f"""u3j_site sit_u; {locals_} {start} i = u3h(a);
                       pro = u3j_gate_slam(&sit_u, u3nc(u3k(i), pro)); {end}"""
        else:
            operation = "reelList"
            fold = """u3a_pile pil_u; u3j_site sit_u; u3_noun *top; u3_noun i; u3_noun t = a;
                      u3a_pile_prep(&pil_u, sizeof(u3_noun), _Alignof(u3_noun));
                      do { u3x_cell(t, &i, &t); top = u3a_push(&pil_u); *top = u3k(i);
                      } while (u3_nul != t);
                      u3j_gate_prep(&sit_u, u3k(b));
                      while (c3n == u3a_pile_done(&pil_u)) {
                        pro = u3j_gate_slam(&sit_u, u3nc(*top, pro));
                        top = u3a_pop(&pil_u);
                      }"""
        expect([block], [f"""{{ u3_noun pro = u3k(u3x_at(u3x_sam_3, b));
            if (u3_nul != a) {{ {fold} {site} return pro; }}"""])
        return signature + f"  {operation} R slam fuel a b"
    if name in ("u3qb_levy", "u3qb_lien"):
        init, stop = ("c3y", "c3n") if name == "u3qb_levy" else ("c3n", "c3y")
        expect([block], [f"""{{ u3_noun pro = {init}; c3_o loz_o;
            if (u3_nul != a) {{ u3j_site sit_u; {locals_}
            {start} i = u3h(a); loz_o = u3x_loob(u3j_gate_slam(&sit_u, u3k(i)));
            if ({stop} == loz_o) {{ pro = {stop}; break; }}
            {end} u3z(a); {site} return pro; }}"""])
        return signature + f"  scan R slam {str(stop == 'c3y').lower()} fuel a b"
    decls = fields + locals_
    if name == "u3qb_turn":
        step = """i = u3h(a); *lit = u3i_defcons(&hed, &tel);
                  *hed = u3j_gate_slam(&sit_u, u3k(i)); lit = tel;"""
        emit = "emitTurn R slam"
    elif name == "u3qb_murn":
        decls = fields + "u3_noun res;" + locals_
        step = """i = u3h(a); res = u3j_gate_slam(&sit_u, u3k(i));
                  if (u3_nul != res) { *lit = u3i_defcons(&hed, &tel);
                  *hed = u3k(u3t(res)); lit = tel; u3z(res); }"""
        emit = "emitMurn R slam"
    else:
        require(name in ("u3qb_skim", "u3qb_skip"), block)
        decls = locals_ + fields
        save = "{ *lit = u3i_defcons(&hed, &tel); *hed = i; lit = tel; }"
        drop = "{ u3z(i); }"
        keep = name == "u3qb_skim"
        yes, no = (save, drop) if keep else (drop, save)
        step = f"""i = u3k(u3k(u3h(a)));
                   if (c3y == u3x_loob(u3j_gate_slam(&sit_u, i))) {yes} else {no}"""
        emit = f"emitFilter R slam {str(keep).lower()}"
    expect([block], [f"""{{ u3_noun pro; u3_noun *lit = &pro;
            if (u3_nul != a) {{ {decls} u3j_site sit_u;
            {start} {step} {end} {site} *lit = u3_nul; return pro; }}"""])
    return signature + f"  buildList R ({emit}) fuel a b"


def lower_sort(fn):
    # Match the two complete helper bodies, including restrict qualifiers,
    # byte counts, pointer offsets, retain/transfer sites and free. The
    # corresponding slice operations live in Jets/SortLoop.lean and Raw.lean.
    if fn.decl.name == "_quicksort":
        expect([fn], ["""static void _quicksort(u3_noun *restrict arr_u, c3_w len_w,
          u3_noun *restrict lef_u, u3_noun *restrict rit_u, u3j_site *sit_u) {
          if (len_w <= 1) return;
          u3_noun pivot = arr_u[0]; c3_w lef_w = 0; c3_w rit_w = 0;
          for (c3_w i_w = 1; i_w < len_w; i_w++) {
            u3_noun sam = u3nc(u3k(arr_u[i_w]), u3k(pivot));
            c3_o hoz_o = u3x_loob(u3j_gate_slam(sit_u, sam));
            if (_(hoz_o)) { lef_u[lef_w++] = arr_u[i_w]; }
            else { rit_u[rit_w++] = arr_u[i_w]; }
          }
          arr_u[lef_w] = pivot;
          memcpy(arr_u, lef_u, lef_w * (sizeof(u3_noun)));
          memcpy((arr_u + lef_w) + 1, rit_u, rit_w * (sizeof(u3_noun)));
          _quicksort(arr_u, lef_w, lef_u, rit_u, sit_u);
          _quicksort((arr_u + lef_w) + 1, rit_w, lef_u, rit_u, sit_u);
        }"""])
        return "-- _quicksort is translated by C.quick."
    if fn.decl.name == "_sort":
        expect([fn], ["""static u3_noun _sort(u3j_site *sit_u, u3_noun list) {
          if (u3_nul == list) return u3_nul;
          c3_w len_w = 1;
          { u3_noun t = u3t(list); while (u3_nul != t) { ++len_w; t = u3t(t); } }
          if (1 == len_w) return u3k(list);
          u3_noun *arr_u = u3a_malloc(((sizeof(u3_noun)) * len_w) * 3);
          u3_noun *lef_u = arr_u + len_w;
          u3_noun *rit_u = lef_u + len_w;
          for (c3_w i_w = 0; i_w < len_w; i_w++) {
            u3a_cell *cel_u = u3a_to_ptr(list);
            arr_u[i_w] = u3k(cel_u->hed);
            list = cel_u->tel;
          }
          _quicksort(arr_u, len_w, lef_u, rit_u, sit_u);
          u3_noun pro = u3_nul;
          for (c3_w i_w = len_w; i_w--;) { pro = u3nc(arr_u[i_w], pro); }
          u3a_free(arr_u);
          return pro;
        }"""])
        return "-- _sort is translated by C.sortBody."
    sig = f"def {fn.decl.name} (slam : Slam H) (abi : Raw.Layout) (fuel : Nat) "
    if fn.decl.name == "u3qb_sort":
        expect([fn], ["""u3_noun u3qb_sort(u3_noun a, u3_noun b) {
          u3_noun pro; u3j_site sit_u;
          if ((u3_nul == a) || (u3_nul == u3t(a))) { return u3k(a); }
          u3j_gate_prep(&sit_u, u3k(b));
          pro = _sort(&sit_u, a);
          u3j_gate_lose(&sit_u);
          return pro;
        }"""])
        return sig + """(a b : Ref) : Op H Ref := do
  if 0 = a.val then return ← R.u3k a
  if 0 = (← u3t R a).val then return ← R.u3k a
  let site ← R.u3k b
  let pro ← sortBody R slam abi fuel a site
  R.u3z site
  pure pro"""
    body = fn.body.block_items
    expect([body[-1]], ["return u3qb_sort(a,b);"])
    return (sig + "(cor : Ref) : Op H Ref := do\n" + statements(body[:-1])
            + "\n  u3qb_sort R slam abi fuel a b")


def lower(fn):
    if fn.decl.name in SOURCES["b/sort"]:
        return lower_sort(fn)
    name = fn.decl.name
    args = fn.decl.type.args.params
    require(all(C(x.type) in ("u3_noun", "u3_atom") for x in args), fn)
    params = " ".join(x.name for x in args)
    body = fn.body.block_items
    if name == "_cqc_dor_atom":
        require(params == "a b" and [C(x) for x in body] == ["return u3r_comp(a, b);"], fn)
        return "-- _cqc_dor_atom inlined into u3r_rift (Jets/API.lean)."
    if name != "_wyt_in":
        require(C(fn.decl.type.type) == "u3_noun", fn)
    if name == "_tap_in":
        return (f"def {name} (R : Runtime H) : Nat → Ref → Ref → Op H Ref\n"
                f"  | 0, _, _ => failure\n  | fuel+1, {params.replace(' ', ', ')} => do\n"
                + statements(body, "    "))
    fuel = "(fuel : Nat) " if name in FUEL else ""
    gate = "(slam : Slam H) " if name in WITH_GATE else ""
    signature = f"def {name} {gate}{fuel}({params} : Ref) : Op H Ref := do\n"
    if name == "u3qb_find":
        require(params == "nedl hstk", fn)
        expect([fn.body], ["""{
          if (u3_nul != nedl) { c3_w i_w = 0;
            while (u3_nul != hstk) {
              u3_noun i_h; u3_noun t_h = hstk; u3_noun i_n; u3_noun t_n = nedl;
              u3x_cell(t_h,&i_h,&t_h); u3x_cell(t_n,&i_n,&t_n);
              while (c3y == u3r_sing(i_n,i_h)) {
                if (u3_nul == t_n) { return u3nc(u3_nul,u3i_word(i_w)); }
                else if (u3_nul == t_h) { break; }
                else { u3x_cell(t_h,&i_h,&t_h); u3x_cell(t_n,&i_n,&t_n); }
              }
              hstk = u3t(hstk); i_w++;
            }
          }
          return u3_nul;
        }"""])
        return signature + "  if 0 = nedl.val then pure nul else findLoop R fuel nedl hstk 0"
    if name == "u3kb_spin":
        require(params == "a b c", fn)
        expect([fn.body], ["""{
          if (u3_nul == a) { u3z(c); return u3nc(u3_nul,b); }
          u3j_site sit_u; u3_noun pro; u3_noun *lit = &pro; u3_noun *hed;
          u3_noun *tel; u3_noun i; u3_noun t; u3j_gate_prep(&sit_u,c);
          do { u3x_cell(a,&i,&t); u3k(i),u3k(t); u3z(a); a=t;
            u3_noun res = u3j_gate_slam(&sit_u,u3nc(i,b)); b=u3k(u3t(res));
            *lit=u3i_defcons(&hed,&tel); *hed=u3k(u3h(res)); lit=tel; u3z(res);
          } while (u3_nul != a);
          *lit=u3_nul; u3j_gate_lose(&sit_u); return u3nc(pro,b);
        }"""])
        return (signature + "  if 0 = a.val then\n    R.u3z c\n    R.u3nc nul b\n"
                "  else spinLoop R slam fuel a b c (.gap []) .pro")
    if name == "u3wb_spin":
        expect([body[-1]], ["return u3kb_spin(u3k(a),u3k(b),u3k(c));"])
        return (signature.replace("(cor : Ref)", "(order : Ref → Ref → Ref → List Ref) (cor : Ref)")
                + statements(body[:-1]) + "\n  retainArgs R (order a b c)\n  u3kb_spin R slam fuel a b c")
    if name in WITH_GATE and name.startswith("u3qb_"):
        require(params == "a b", fn)
        return gate_loop(name, fn.body, signature)
    if name.startswith(("u3wf_", "u3qf_")):
        return constructor(name, signature, body)
    if name in ("u3qb_lent", "_wyt_in", "u3qdi_wyt"):
        require(params == "a", fn)
        return measure(name, signature, fn.decl, body)
    if name in ("u3qb_reap", "u3qb_slag", "u3qb_snag", "u3qb_scag"):
        require(params == "a b", fn)
        return counted(name, signature, body)
    if name == "u3wb_need":
        decl, check = body
        expect([decl, check.cond, check.iftrue], ["u3_noun a",
               "u3_none == (a = u3r_at(u3x_sam, cor))", "{return u3m_bail(c3__exit);}"])
        return signature + "  let a ← sample R cor\n" + statements(check.iffalse.block_items)
    if name == "u3qb_zing":
        require(params == "a", fn)
        return zing(signature, body)
    if name == "u3qb_weld":
        # The loop carries the input tail, source of the suffix, current
        # writable pointer, and the partially initialized object behind pro.
        pro, lit, block, *finish = body
        require(params == "a b" and C(pro) == "u3_noun pro"
                and C(lit) == "u3_noun *lit = &pro" and isinstance(block, c.Compound), fn)
        hed, tel, i, t, loop = block.block_items
        require([C(x) for x in (hed, tel, i)] == ["u3_noun *hed", "u3_noun *tel", "u3_noun i"]
                and t.name == "t" and isinstance(loop, c.While), fn)
        return ("def weldLoop : Nat → Ref → Ref → Draft → Slot → Op H Ref\n"
                "  | 0, _, _, _, _ => failure\n  | fuel+1, t, b, pro, lit => do\n"
                f"    if {comparison(loop.cond)} then\n"
                + statements(loop.stmt.block_items, "      ", pointers=True)
                + "\n      weldLoop fuel t b pro lit\n    else\n"
                + statements(finish, "      ", pointers=True)
                + "\n\n" + signature + "  let pro := Draft.gap []\n  let lit := Slot.pro\n"
                + statements([t]) + "\n  weldLoop R fuel t b pro lit")
    if name == "u3qb_flop":
        # The live variables across this loop are t and b. i is an out-parameter.
        i, t, b, loop, ret = body
        require(C(i) == "u3_noun i" and t.name == "t" and b.name == "b"
                and isinstance(loop, c.While) and isinstance(ret, c.Return), fn)
        return ("def flopLoop : Nat → Ref → Ref → Op H Ref\n"
                "  | 0, _, _ => failure\n  | fuel+1, t, b => do\n"
                f"    if {comparison(loop.cond)} then\n"
                + statements(loop.stmt.block_items, "      ") +
                "\n      flopLoop fuel t b\n    else\n" + statements([ret], "      ")
                + "\n\n" + signature + statements([t, b]) + "\n  flopLoop R fuel t b")
    return signature + statements(body)


def helper_digest():
    """Flag edits to hand-modeled helpers so they get a fresh review."""
    noun = HERE.parent / "pkg" / "noun"
    aliases = (noun / "jets" / "w.h").read_text()
    if not re.search(r"^#\s*define\s+u3wdb_wyt\s+u3wdi_wyt\s*$", aliases, re.M):
        raise ValueError("review shared wyt implementation in jets/w.h")
    defs = (noun.parent / "c3" / "defs.h").read_text()
    for name, bit in (("c3y", 0), ("c3n", 1)):
        if not re.search(rf"^#\s*define\s+{name}\s+{bit}\s*$", defs, re.M):
            raise ValueError(f"review loobean {name} in c3/defs.h")
    header = (noun / "xtract.h").read_text()
    for name, axis in [("u3x_sam", 6), ("u3x_sam_2", 12), ("u3x_sam_3", 13), ("u3x_con_sam", 30), ("u3x_con_2", 14)]:
        if not re.search(rf"#\s*define\s+{name}\s+\(c3_w\){axis}\b", header):
            raise ValueError(f"review axis {name} in xtract.h")
    helpers = {
        "retrieve.c": ("u3r_bite", "u3r_bit", "_cr_chop_words", "_cr_chop_bits", "u3r_chop_atom", "u3r_met", "_comp_words", "u3r_comp", "u3r_p", "_cr_sing_push", "_cr_sing_wed",
                       "_cr_sing_walk", "_cr_sing", "u3r_sing_imp", "u3r_rift"),
        "jets.c": ("u3j_gate_prep", "u3j_gate_slam", "u3j_gate_lose"),
        "imprison.c": ("_ci_defcons_cold", "u3i_defcons", "u3i_trel"),
    }
    digest = hashlib.sha256()
    # Manual layer C models include preprocessor branches and slab writes.
    # Pin complete translation units (including wrappers) for review.
    for path in ("c/clz.c", "c/ctz.c", "c/ham.c", "c/c0n.c", "c/mix.c", "c/dis.c", "c/bitwise.h",
                 "c/can.c", "c/rap.c", "c/cat.c", "c/cut.c", "c/cap.c", "c/mas.c", "c/peg.c",
                 "c/lsh.c", "c/rsh.c", "c/end.c", "c/met.c", "c/xeb.c", "c/bex.c", "c/dvr.c", "a/divide.h", "a/limbs.h"):
        digest.update((noun / "jets" / path).read_bytes())
    for filename, names in helpers.items():
        source = (noun / filename).read_text()
        for f in names:
            # These helpers place the name and closing brace at column zero.
            pattern = rf"^{f}\(.*?^}}"
            body, = re.findall(pattern, source, flags=re.M | re.S)
            digest.update(body.encode())
    return digest.hexdigest()


def lift():
    chunks = ["-- Generated by lift.py. Do not edit.\n"
              f"-- Reviewed runtime helpers (SHA-256) {helper_digest()}\n"
              "import Jets.FindLoop\nimport Jets.SortLoop\n\nnamespace Jets.C",
              "variable {H : Type} (R : Runtime H)"]
    for path, names in SOURCES.items():
        source = HERE.parent / "pkg" / "noun" / "jets" / (path + ".c")
        text = re.sub(r"/\*.*?\*/|//[^\n]*|^#include [^\n]*", "", source.read_text(),
                      flags=re.S | re.M)
        if path == "b/sort":
            text = text.replace("static_assert(", "_Static_assert(")
        if path == "b/reel":
            text = text.replace("alignof(", "_Alignof(")
        if path in ("f/cons", "f/core"):
            text = re.sub(r"^#if 0$.*?^#endif$", "", text, flags=re.S | re.M)
        text = re.sub(r"u3r_mean\((\w+),\s*\{(\w+),\s*(&\w+)\},\s*\{(\w+),\s*(&\w+)\}\)",
                      r"u3r_mean2(\1, \2, \3, \4, \5)", text)
        # Expose the braced macro arguments as ordinary C expressions.
        text = re.sub(r"u3x_mean\((\w+),\s*\{(\w+),\s*(&\w+)\},\s*\{(\w+),\s*(&\w+)\}\);",
                      r"u3x_mean2(\1, \2, \3, \4, \5);", text)
        text = re.sub(r"u3x_mean\((\w+),\s*\{(\w+),\s*(&\w+)\}\);",
                      r"u3x_mean1(\1, \2, \3);", text)
        text = re.sub(r'STATIC_ASSERT\(\s*\(c3_w_max > u3a_cells\),\s*"[a-z ]+ precision"\s*\);', "", text)
        types = "typedef int u3_noun, u3_atom, c3_i, c3_w, c3_o, u3j_site, u3a_pile, u3a_cell;\n"
        ast = c_parser.CParser().parse(types + text, str(source))
        if path == "b/sort":
            expect([x for x in ast.ext if isinstance(x, c.StaticAssert)], [
                '_Static_assert(c3_w_max > u3a_cells,"length precision")',
                '_Static_assert(u3a_cells < (SIZE_MAX / (3 * (sizeof(u3_noun)))),"allocation size overflow")',
            ])
        funcs = {x.decl.name: x for x in ast.ext if isinstance(x, c.FuncDef)}
        chunks.append("-- pkg/noun/jets/" + path + ".c")
        chunks.extend(lower(funcs[name]) for name in names)
    return "\n\n".join(chunks + ["end Jets.C\n"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    output = lift()
    if args.write:
        OUT.write_text(output)
    elif output != OUT.read_text():
        raise SystemExit("C lift differs. Review the changes before using --write.")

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
SOURCES = {
    "a/lth": ["u3qa_lth", "u3wa_lth"],
    "a/min": ["u3qa_min", "u3wa_min", "u3ka_min"],
    "b/flop": ["u3qb_flop", "u3wb_flop", "u3kb_flop"],
    "b/weld": ["u3qb_weld", "u3wb_weld", "u3kb_weld"],
    "c/dor": ["_cqc_dor_atom", "u3qc_dor", "u3wc_dor"],
    "d/in_tap": ["_tap_in", "u3qdi_tap", "u3wdi_tap", "u3kdi_tap"],
}
FUEL = {"u3qb_flop", "u3wb_flop", "u3kb_flop", "u3qb_weld", "u3wb_weld", "u3kb_weld",
        "_tap_in", "u3qdi_tap", "u3wdi_tap", "u3kdi_tap"}
C = c_generator.CGenerator().visit


def require(test, node):
    if not test:
        raise ValueError(f"unsupported C at {node.coord}: {C(node)}")


def var(x):
    require(isinstance(x, c.ID), x)
    return "nul" if x.name == "u3_nul" else x.name


def comparison(e):
    require(isinstance(e, c.BinaryOp), e)
    a, b = e.left, e.right
    if e.op == "||":
        return f"{comparison(a)} ∨ {comparison(b)}"
    if e.op == "==" and C(a) == "c3n":
        require(isinstance(b, c.FuncCall) and var(b.name) == "u3ud", b)
        x, = b.args.exprs
        return f"isAtom {var(x)} = false"
    op = {"==": "=", "!=": "≠", ">=": "≥", "<": "<"}[e.op]
    if isinstance(a, c.ID) and a.name == "u3_nul":
        return f"(0 : Noun) {op} {var(b)}.val"

    def operand(x):
        if isinstance(x, c.FuncCall):
            require(var(x.name) in ("u3r_comp", "u3r_rift"), x)
            return f"(← {action(x)})"
        require(C(x) in ("-1", "0"), x)
        return f"({C(x)} : Int)"

    return f"{operand(a)} {op} {operand(b)}"


def action(e):
    if isinstance(e, c.ID):
        return "pure " + var(e)
    if isinstance(e, c.TernaryOp):
        return f"if {comparison(e.cond)} then {action(e.iftrue)} else {action(e.iffalse)}"
    require(isinstance(e, c.FuncCall), e)
    f, args = var(e.name), e.args.exprs
    if f == "u3m_bail":
        require(C(e) == "u3m_bail(c3__fail)", e)
        return "failure"
    if f == "u3x_at":
        axis, core = args
        require(var(axis) == "u3x_sam", e)
        return f"sample R {var(core)}"
    if f == "__":
        test, = args
        return f"pure (flag ({comparison(test)}))"
    if f == "u3nc":
        head, tail = args
        return f"consM R ({action(head)}) ({action(tail)})"
    if f == "u3r_rift":
        a, b, callback = args
        require(var(callback) == "_cqc_dor_atom", e)
        args = [a, b]
    if f in ("u3k", "u3z"):
        x, = args
        return f"R.{f} {var(x)}"
    require(f in FUEL or f in ("u3r_comp", "u3r_rift", "u3qa_min", "u3qa_lth", "u3qc_dor", "u3h", "u3t"), e)
    terms = [var(x) if isinstance(x, c.ID) else f"(← {action(x)})" for x in args]
    return " ".join([f, "R"] + (["fuel"] if f in FUEL else []) + terms)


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
            require(i == len(xs) - 1 and x.iffalse is not None, x)
            lines.append(indent + "if " + comparison(x.cond) + " then")
            lines.append(statements(x.iftrue.block_items, indent + "  "))
            lines.append(indent + "else")
            lines.append(statements(x.iffalse.block_items, indent + "  "))
            continue
        else:
            raise ValueError(C(x))
        lines.append(indent + stmt)
    return "\n".join(lines)


def lower(fn):
    name = fn.decl.name
    args = fn.decl.type.args.params
    require(all(C(x.type) in ("u3_noun", "u3_atom") for x in args), fn)
    params = " ".join(x.name for x in args)
    body = fn.body.block_items
    if name == "_cqc_dor_atom":
        require(params == "a b" and [C(x) for x in body] == ["return u3r_comp(a, b);"], fn)
        return "-- _cqc_dor_atom inlined into u3r_rift (Jets/API.lean)."
    require(C(fn.decl.type.type) == "u3_noun", fn)
    if name == "_tap_in":
        return (f"def {name} (R : Runtime H) : Nat → Ref → Ref → Op H Ref\n"
                f"  | 0, _, _ => failure\n  | fuel+1, {params.replace(' ', ', ')} => do\n"
                + statements(body, "    "))
    fuel = "(fuel : Nat) " if name in FUEL else ""
    signature = f"def {name} {fuel}({params} : Ref) : Op H Ref := do\n"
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
    header = (noun / "xtract.h").read_text()
    for name, axis in [("u3x_sam", 6), ("u3x_sam_2", 12), ("u3x_sam_3", 13), ("u3x_con_sam", 30)]:
        if not re.search(rf"#\s*define\s+{name}\s+\(c3_w\){axis}\b", header):
            raise ValueError(f"review axis {name} in xtract.h")
    helpers = {
        "retrieve.c": ("_comp_words", "u3r_comp", "_cr_sing_push", "_cr_sing_wed",
                       "_cr_sing_walk", "u3r_rift"),
        "imprison.c": ("_ci_defcons_cold", "u3i_defcons"),
    }
    digest = hashlib.sha256()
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
              "import Jets.API\nimport Jets.Deferred\n\nnamespace Jets.C",
              "variable {H : Type} (R : Runtime H)"]
    for path, names in SOURCES.items():
        source = HERE.parent / "pkg" / "noun" / "jets" / (path + ".c")
        text = re.sub(r"/\*.*?\*/|//[^\n]*|^#include [^\n]*", "", source.read_text(),
                      flags=re.S | re.M)
        # Expose the braced macro arguments as ordinary C expressions.
        text = re.sub(r"u3x_mean\((\w+),\s*\{(\w+),\s*(&\w+)\},\s*\{(\w+),\s*(&\w+)\}\);",
                      r"u3x_mean2(\1, \2, \3, \4, \5);", text)
        text = re.sub(r"u3x_mean\((\w+),\s*\{(\w+),\s*(&\w+)\}\);",
                      r"u3x_mean1(\1, \2, \3);", text)
        types = "typedef int u3_noun, u3_atom, c3_i;\n"
        ast = c_parser.CParser().parse(types + text, str(source))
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

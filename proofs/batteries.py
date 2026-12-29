"""Extract unjetted formulas from /sys/hoon using Vere's evaluator."""
import argparse
import re
import subprocess
import textwrap
from pathlib import Path

URBIT = "e1503d28f5d9d0d5622d74eeb96d19e5c1b2ea56"
OUT = Path(__file__).with_name("Jets") / "Batteries.lean"
ARMS = {
    "dec": "-:dec",
    "lth": "-:lth",
    "min": "-:min",
    "lte": "-:lte",
    "gte": "-:gte",
    "gth": "-:gth",
    "max": "-:max",
    "add": "-:add",
    "need": "-:need",
    "lent": "-:lent",
    "reap": "-:reap",
    "slag": "-:slag",
    "snag": "-:snag",
    "scag": "-:scag",
    "welp": "-:welp",
    "zing": "-:zing",
    "levy": "-:levy",
    "lien": "-:lien",
    "turn": "-:turn",
    "skim": "-:skim",
    "skid": "-:skid",
    "skip": "-:skip",
    "murn": "-:murn",
    "roll": "-:roll",
    "reel": "-:reel",
    "flop": "-:flop",
    "weld": "-:weld",
    "dor": "-:dor",
    "tap": ".*(-:in [0 122])",
    "wyt": ".*(-:in [0 60])",
    "cell": "-:cell",
    "face": "-:face",
    "core": "-:core",
    "cons": "-:cons",
    **{("low" if arm == "end" else arm): "-:" + arm for arm in
       ("mul", "sub", "dvr", "div", "mod", "bex", "rsh", "lsh", "end", "met", "xeb", "cap", "mas", "peg",
        "cat", "cut", "can", "rap", "con", "dis", "mix", "ham", "ctz", "clz")},
    "mkCut": ".*(+7:ham [0 668])",
    "mkLsh": ".*(+7:cat [0 663])",
    "mkLow": ".*(+7:cut [0 10.711])",
    "mkCat": ".*(+7:rap [0 166])",
    "mkMul": ".*(+15:bex [0 8])",
    "mkSub": ".*(+7:dvr [0 79])",
    "mkDvr": ".*(+7:div [0 298])",
    "mkDiv": ".*(+7:cap [0 1.198])",
    "mkMod": ".*(+7:mas [0 157])",
    "mkBex": ".*(+7:rsh [0 2.676])",
    "mkRsh": ".*(+7:met [0 21.438])",
    "mkMet": ".*(+7:xeb [0 10.710])",
    "mkLte": ".*(+7:gth [0 148])",
    "mkGth": ".*(+7:max [0 75])",
    "mkWelp": ".*(+7:zing [0 195.540])",
    "mkAdd": ".*(+15:in [0 36])",
    "mkDec": ".*(+7:lth [0 2.398])",
    "mkLth": ".*(+7:min [0 2.399])",
    "mkHomo": ".*(+7:flop [0 1.564.411])",
    "spin": "-:spin",
    "find": "-:find",
    "sort": "-:sort",
    "mkSkid": ".*(+7:sort [0 12.515.326])",
    "mkWeld": ".*(+7:sort [0 12.515.316])",
    "mkFlop": ".*(+7:spin [0 3.128.703])",
    "pow": "-:pow",
    "mkDis": ".*(+7:pow [0 1.518])",
    **{arm: "-:" + arm for arm in
       ("rip", "rep", "swp", "rev", "rig", "sqt", "sew", "hew", "aor", "muk", "mug", "gor", "mor")},
    **{arm: "-:" + arm + ":po" for arm in ("tos", "tod", "ins", "ind")},
    "mkMug": ".*(+7:gor [0 12.217])",
    "mkDor": ".*(+7:gor [0 183])",
    "mkMuk": ".*(+7:mug [0 12.216])",
    "mkMix": ".*(+7:mug [0 188])",
    "mkRip": ".*(+7:swp [0 330])",
    "mkRep": ".*(+7:swp [0 1.343])",
    "mkSwp": ".*(+7:rev [0 2.678])",
    "mkCan": ".*(+7:sew [0 42.879])",
    "mkXeb": ".*(+7:sqt [0 10.716])",
    "sis": ".*(+7:tos:po [0 12])",
    "dex": ".*(+7:tod:po [0 13])",
    "mkTos": ".*(+7:ins:po [0 23])",
    "mkTod": ".*(+7:ind:po [0 10])",
    "mkCon": ".*(+7:con [0 756])",
    "sit": "-:~(sit fe 5)",
    "sum": "-:~(sum fe 5)",
    "rol": "-:~(rol fe 5)",
    "fe": "-:~(. fe 5)",
    "mkFe": ".*(+7:muk [0 670])",
}
# Check the same constructors at every site using the shared context lemmas.
SHARED = {
    ".*(+15:clz [0 79])": "mkSub",
    ".*(+15:clz [0 8])": "mkMul",
    ".*(+7:clz [0 2.676])": "mkBex",
    ".*(+7:clz [0 10.710])": "mkMet",
    ".*(+7:clz [0 10.711])": "mkLow",
    ".*(+7:ctz [0 668])": "mkCut",
    ".*(+7:ham [0 10.710])": "mkMet",
    ".*(+15:ham [0 2.398])": "mkDec",
    **{f".*(+7:{arm} [0 {axis}])": name
       for arm in ("con", "dis", "mix")
       for axis, name in (("21.438", "mkRsh"), ("10.711", "mkLow"), ("663", "mkLsh"))},
    ".*(+7:can [0 663])": "mkLsh",
    ".*(+7:can [0 10.711])": "mkLow",
    ".*(+7:cat [0 10.710])": "mkMet",
    ".*(+7:cut [0 21.438])": "mkRsh",
    ".*(+7:mul [0 36])": "mkAdd",
    ".*(+7:dvr [0 2.399])": "mkLth",
    ".*(+7:mod [0 298])": "mkDvr",
    ".*(+7:peg [0 8])": "mkMul",
    ".*(+7:peg [0 1.198])": "mkDiv",
    ".*(+7:peg [0 157])": "mkMod",
    ".*(+7:mas [0 1.198])": "mkDiv",
    **{f".*(+15:{arm} [0 36])": "mkAdd" for arm in ("can", "cat")},
    **{f".*(+7:{arm} [0 2.676])": "mkBex" for arm in ("lsh", "end")},
    ".*(+7:spin [0 1.564.411])": "mkHomo",
    ".*(+7:turn [0 1.564.411])": "mkHomo",
    ".*(+7:murn [0 1.564.411])": "mkHomo",
    ".*(-:by [0 54])": "wyt",
    ".*(+15:by [0 36])": "mkAdd",
    **{f".*(+7:{arm} [0 2.398])": "mkDec" for arm in ("add", "min", "gte", "lte", "gth", "max")},
    **{f".*(+7:{arm} [0 2.399])": "mkLth" for arm in ("lte", "gte", "gth", "max")},
    ".*(+7:max [0 148])": "mkLte",
    **{f".*(+15:{arm} [0 2.398])": "mkDec"
       for arm in ("dor", "reap", "slag", "snag", "scag", "in", "by")},
    ".*(+15:dor [0 2.399])": "mkLth",
    ".*(+15:pow [0 8])": "mkMul",
    ".*(+15:pow [0 1.198])": "mkDiv",
}


def noun(tokens):
    t = tokens.pop()
    if t != "[":
        return int(t.replace(".", ""))
    xs = [noun(tokens)]
    while tokens[-1] != "]":
        xs.append(noun(tokens))
    tokens.pop()
    if len(xs) < 2:
        raise ValueError("expected a cell")
    x = xs.pop()
    while xs:
        x = (xs.pop(), x)
    return x


def lean(x, names):
    if x in names:
        return names[x]
    if isinstance(x, int):
        return str(x)
    a, b = x
    head = lean(a, names)
    if isinstance(a, tuple) and a not in names:
        head = f"({head})"
    return f"{head} ◃ {lean(b, names)}"


def extract(vere, repo):
    hoon = subprocess.check_output(["git", "-C", repo, "show", URBIT + ":pkg/arvo/sys/hoon.hoon"])
    query = "[" + " ".join([*ARMS.values(), *SHARED]) + " 0]"
    raw = subprocess.check_output([vere, "eval"], input=b"=>\n" + hoon + b"\n" + query.encode() + b"\n")
    result = re.sub(r"\x1b\[[0-9;]*m", "", raw.decode()).strip()
    if not re.fullmatch(r"[\[\]\d.\s]+", result):
        raise ValueError(result[:200])
    tokens = re.findall(r"\[|\]|[\d.]+", result)[::-1]
    data = noun(tokens)
    if tokens:
        raise ValueError("trailing output")
    text = ("-- Generated by batteries.py from urbit/urbit " + URBIT +
            "\nimport Jets.Noun\n\nnamespace Jets.Battery\n")
    names = {}
    for key, expr in ARMS.items():
        value, data = data
        body = textwrap.fill(lean(value, names), width=96, initial_indent="  ",
                             subsequent_indent="  ", break_long_words=False)
        text += f"\n-- {expr}\ndef {key} : Noun :=\n{body}\n"
        names[value] = key
    for expr, expected in SHARED.items():
        value, data = data
        if names.get(value) != expected:
            raise ValueError(f"{expr} no longer contains {expected}")
    if data != 0:
        raise ValueError("expected the end of the result list")
    return text + "\nend Jets.Battery\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("vere")
    parser.add_argument("repo")
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args()
    output = extract(args.vere, args.repo)
    if args.write:
        OUT.write_text(output)
    elif output != OUT.read_text():
        raise SystemExit("Nock batteries differ. Review the changes before using --write.")

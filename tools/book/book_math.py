"""TeX formulas to MathML, for the few commands a rendering book needs.

Browsers draw MathML themselves, so formulas need no script, no picture and
no network. This is a small subset on purpose: anything it does not know is
an error, not a guess.
"""
import html
import re


class MathError(Exception):
    pass


SYMBOLS = {
    # Greek
    "alpha": "α", "beta": "β", "gamma": "γ", "delta": "δ", "epsilon": "ε", "varepsilon": "ε", "zeta": "ζ",
    "eta": "η", "theta": "θ", "lambda": "λ", "mu": "μ", "nu": "ν", "xi": "ξ", "pi": "π", "rho": "ρ",
    "sigma": "σ", "tau": "τ", "phi": "φ", "varphi": "φ", "chi": "χ", "psi": "ψ", "omega": "ω",
    "Gamma": "Γ", "Delta": "Δ", "Theta": "Θ", "Lambda": "Λ", "Pi": "Π", "Sigma": "Σ", "Phi": "Φ",
    "Psi": "Ψ", "Omega": "Ω", "infty": "∞", "partial": "∂", "nabla": "∇", "ell": "ℓ",
}
OPERATORS = {
    "cdot": "·", "times": "×", "div": "÷", "pm": "±", "le": "≤", "leq": "≤", "ge": "≥", "geq": "≥",
    "ne": "≠", "neq": "≠", "approx": "≈", "equiv": "≡", "propto": "∝", "sim": "∼", "to": "→",
    "rightarrow": "→", "in": "∈", "cup": "∪", "cap": "∩", "subset": "⊂", "dots": "…", "ldots": "…",
    "cdots": "⋯", "mid": "|", "langle": "⟨", "rangle": "⟩", "lfloor": "⌊", "rfloor": "⌋",
    "lceil": "⌈", "rceil": "⌉", "circ": "∘", "prime": "′", "|": "‖", "{": "{", "}": "}", "%": "%",
}
BIG = {"int": "∫", "iint": "∬", "oint": "∮", "sum": "∑", "prod": "∏"}
FUNCTIONS = {"sin", "cos", "tan", "arcsin", "arccos", "arctan", "exp", "ln", "log", "max", "min", "lim", "det"}
SPACES = {",": "0.17em", ":": "0.22em", ";": "0.28em", " ": "0.3em", "quad": "1em", "qquad": "2em", "!": "-0.17em"}
ACCENTS = {"hat": "^", "bar": "¯", "vec": "→", "tilde": "~"}
FONTS = {"mathbf": "bold", "mathrm": "normal", "mathcal": "script"}

TOKEN = re.compile(r"\s+|\\[A-Za-z]+|\\.|[0-9]+(?:\.[0-9]+)?|.", re.S)


def _bold(text):
    """Mathematical bold letters: MathML Core has no 'bold' attribute."""
    out = []
    for c in text:
        if "A" <= c <= "Z":
            c = chr(0x1D400 + ord(c) - ord("A"))
        elif "a" <= c <= "z":
            c = chr(0x1D41A + ord(c) - ord("a"))
        elif "0" <= c <= "9":
            c = chr(0x1D7CE + ord(c) - ord("0"))
        out.append(c)
    return "".join(out)


class _Parser:
    def __init__(self, source):
        self.tokens = [t for t in TOKEN.findall(source) if not t.isspace()]
        self.raw = TOKEN.findall(source)
        self.at = 0
        self.depth = 0

    def peek(self):
        return self.tokens[self.at] if self.at < len(self.tokens) else None

    def take(self):
        token = self.peek()
        if token is None:
            raise MathError("the formula ends too early")
        self.at += 1
        return token

    def row(self, end=None):
        """Everything up to the token `end`, or to the end of the formula."""
        self.depth += 1
        if self.depth > 50:
            raise MathError("nested too deeply")
        parts = []
        while True:
            token = self.peek()
            if token is None:
                if end is not None:
                    raise MathError(f"'{end}' is missing")
                break
            if token == end:
                self.at += 1
                break
            if token == "}" or token == "\\right":
                raise MathError(f"'{token}' without a beginning")
            parts.append(self.scripts())
        self.depth -= 1
        return parts[0] if len(parts) == 1 else "<mrow>" + "".join(parts) + "</mrow>"

    def scripts(self):
        big = self.peek() is not None and self.peek()[1:] in BIG
        limits = self.peek() in ("\\sum", "\\prod", "\\max", "\\min", "\\lim")
        base = self.atom()
        sub = sup = None
        while self.peek() in ("_", "^"):
            which = self.take()
            if (sub if which == "_" else sup) is not None:
                raise MathError(f"two '{which}' in a row")
            if which == "_":
                sub = self.atom()
            else:
                sup = self.atom()
        names = ("munder", "mover", "munderover") if limits else ("msub", "msup", "msubsup")
        if sub is not None and sup is not None:
            base = f"<{names[2]}>{base}{sub}{sup}</{names[2]}>"
        elif sub is not None:
            base = f"<{names[0]}>{base}{sub}</{names[0]}>"
        elif sup is not None:
            base = f"<{names[1]}>{base}{sup}</{names[1]}>"
        return base

    def text_argument(self):
        """The literal text of {...}, spaces kept."""
        if self.take() != "{":
            raise MathError("'{' expected")
        # Find the same place in the token list that still has its spaces.
        index = seen = 0
        while seen < self.at:
            if not self.raw[index].isspace():
                seen += 1
            index += 1
        text = ""
        while True:
            if index >= len(self.raw):
                raise MathError("'}' is missing")
            token = self.raw[index]
            index += 1
            if not token.isspace():
                self.at += 1
            if token == "}":
                return text
            text += token

    def delimiter(self):
        token = self.take()
        if token == ".":
            return ""
        if token.startswith("\\"):
            if token[1:] not in OPERATORS:
                raise MathError(f"'{token}' is not a bracket")
            token = OPERATORS[token[1:]]
        return f'<mo stretchy="true">{html.escape(token)}</mo>'

    def atom(self):
        token = self.take()
        if token == "{":
            return self.row("}")
        if token in ("^", "_", "}"):
            raise MathError(f"unexpected '{token}'")
        if token[0].isdigit():
            return f"<mn>{token}</mn>"
        if not token.startswith("\\") or token == "\\":
            if token.isalpha():
                return f"<mi>{html.escape(token)}</mi>"
            stretchy = ' stretchy="false"' if token in "()[]|" else ""
            return f"<mo{stretchy}>{html.escape('−' if token == '-' else token)}</mo>"
        name = token[1:]
        if name in SYMBOLS:
            return f"<mi>{SYMBOLS[name]}</mi>"
        if name in BIG:
            return f'<mo largeop="true">{BIG[name]}</mo>'
        if name in OPERATORS:
            return f"<mo>{html.escape(OPERATORS[name])}</mo>"
        if name in FUNCTIONS:
            return f'<mi mathvariant="normal">{name}</mi>'
        if name in SPACES:
            return f'<mspace width="{SPACES[name]}"></mspace>'
        if name == "frac":
            return f"<mfrac>{self.atom()}{self.atom()}</mfrac>"
        if name == "sqrt":
            return f"<msqrt>{self.atom()}</msqrt>"
        if name in ACCENTS:
            return f'<mover accent="true">{self.atom()}<mo>{ACCENTS[name]}</mo></mover>'
        if name == "text":
            return f"<mtext>{html.escape(self.text_argument())}</mtext>"
        if name in FONTS:
            text = self.text_argument().strip()
            if FONTS[name] == "bold":
                return f'<mi mathvariant="normal">{html.escape(_bold(text))}</mi>'
            return f'<mi mathvariant="normal">{html.escape(text)}</mi>'
        if name == "left":
            opening = self.delimiter()
            inner = self.row("\\right")
            return f"<mrow>{opening}{inner}{self.delimiter()}</mrow>"
        raise MathError(f"'{token}' is not supported")


def to_mathml(source, block=False):
    """MathML for a TeX formula. Raises MathError."""
    if not source.strip():
        raise MathError("empty formula")
    body = _Parser(source).row()
    display = ' display="block"' if block else ""
    return f"<math{display}><mrow>{body}</mrow></math>"

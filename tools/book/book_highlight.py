"""Syntax highlighting: one regular expression per language.

`highlight` returns one HTML string per line, so that every line can carry
its number. Classes: c comment, s string, n number, k keyword, t type,
v name from the Vulkan API, p preprocessor or attribute.
"""
import html
import re

_C_KEYWORDS = """alignas alignof auto break case catch class const consteval constexpr constinit const_cast continue
co_await co_return co_yield decltype default delete do dynamic_cast else enum explicit export extern false final for
friend goto if inline mutable namespace new noexcept nullptr operator override private protected public register
reinterpret_cast requires return sizeof static static_assert static_cast struct switch template this thread_local
throw true try typedef typeid typename union using virtual volatile while concept"""
_C_TYPES = r"(?:u?int(?:8|16|32|64)?_t|s?size_t|uintptr_t|bool|char|double|float|int|long|short|signed|unsigned|void)"
_SLANG_KEYWORDS = _C_KEYWORDS + """ import module interface extension associatedtype func let var in out inout
uniform groupshared discard property get set where __init"""
_SLANG_TYPES = (r"(?:(?:u?int|float|half|double|bool|min16float|uint8_t|uint16_t)(?:[1-4](?:x[1-4])?)?|void|vector|"
                r"matrix|\w*(?:Texture(?:2D|3D|Cube)?|Buffer|Sampler)\w*|SamplerState|RayQuery|RayDesc|"
                r"RaytracingAccelerationStructure|ConstantBuffer)")
_CMAKE_KEYWORDS = """if elseif else endif foreach endforeach while endwhile function endfunction macro endmacro return
break continue include set unset list string file math message option project add_executable add_library add_test
add_subdirectory add_custom_command add_custom_target target_link_libraries target_include_directories
target_compile_options target_compile_definitions set_tests_properties set_property get_filename_component
execute_process find_package find_program configure_file enable_testing cmake_minimum_required
cmake_parse_arguments separate_arguments"""
_PS_KEYWORDS = """begin break catch class continue data do else elseif end exit filter finally for foreach from
function if in param process return switch throw trap try until using while"""
_PY_KEYWORDS = """False None True and as assert async await break class continue def del elif else except finally for
from global if import in is lambda nonlocal not or pass raise return try while with yield"""


def _words(words):
    return r"\b(?:" + "|".join(sorted(words.split(), key=len, reverse=True)) + r")\b"


_NUMBER = r"\b(?:0[xX][0-9a-fA-F']+|0[bB][01']+|\d[\d']*(?:\.\d*)?(?:[eE][+-]?\d+)?)[uUlLfFhH]*\b|(?<![\w.])\.\d+[fF]?\b"
_C_STRING = r'"(?:\\.|[^"\\\n])*(?:"|$)|' + r"(?<!\w)'(?:\\.|[^'\\\n])+'"


def _c_family(keywords, types, attribute):
    return [
        ("c", r"//[^\n]*|/\*(?:[^*]|\*(?!/))*(?:\*/|\Z)"),
        ("s", r'R"([^()\s\\]{0,16})\((?:.|\n)*?(?:\)\1"|\Z)|' + _C_STRING),
        ("p", r"^[ \t]*#[ \t]*\w+" + ("|" + attribute if attribute else "")),
        ("k", _words(keywords)),
        ("t", r"\b" + types + r"\b"),
        ("v", r"\b(?:vk[A-Z]\w*|Vk[A-Z]\w*|VK_\w+|vma[A-Z]\w*|Vma[A-Z]\w*|VMA_\w+)\b"),
        ("n", _NUMBER),
    ]


_LANGUAGES = {
    "cpp": _c_family(_C_KEYWORDS, _C_TYPES, r"\[\[[^\]\n]*\]\]"),
    "slang": _c_family(_SLANG_KEYWORDS, _SLANG_TYPES, r"\[\[?[A-Za-z_][^\]\n]*\]\]?(?=\s*$)|\bSV_\w+"),
    "cmake": [
        ("c", r"#\[\[(?:.|\n)*?(?:\]\]|\Z)|#[^\n]*"),
        ("s", r'"(?:\\.|[^"\\])*(?:"|\Z)'),
        ("v", r"\$<|\$(?:ENV|CACHE)?\{[^{}\n]*\}"),
        ("k", r"(?i:" + _words(_CMAKE_KEYWORDS) + r")(?=\s*\()"),
        ("t", r"\b[A-Z][A-Z_]{2,}\b(?!\s*\()"),
        ("n", r"(?<![\w.-])\d+(?:\.\d+)*\b"),
    ],
    "powershell": [
        ("c", r"<#(?:.|\n)*?(?:#>|\Z)|(?<!\w)#[^\n]*"),
        ("s", r"@'\n(?:.|\n)*?(?:\n'@|\Z)|" + r'"(?:`.|[^"`])*(?:"|\Z)|' + r"'[^']*(?:'|\Z)"),
        ("v", r"\$(?:\{[^}\n]*\}|\w+(?::\w+)?)"),
        ("k", r"(?i:" + _words(_PS_KEYWORDS) + r")"),
        ("t", r"\b[A-Z][a-z]+-[A-Z]\w+\b|\[[A-Za-z][\w.]*(?:\[\])?\]"),
        ("p", r"(?<=\s)-[A-Za-z]\w*"),
        ("n", r"\b\d+(?:\.\d+)?\b"),
    ],
    "python": [
        ("c", r"#[^\n]*"),
        ("s", r'\b[rbfRBF]{0,2}"""(?:.|\n)*?(?:"""|\Z)|"""(?:.|\n)*?(?:"""|\Z)|'
              r"'''(?:.|\n)*?(?:'''|\Z)|" + r'"(?:\\.|[^"\\\n])*(?:"|$)|' + r"'(?:\\.|[^'\\\n])*(?:'|$)"),
        ("p", r"^[ \t]*@[\w.]+"),
        ("k", _words(_PY_KEYWORDS)),
        ("n", _NUMBER),
    ],
    "json": [
        ("s", r'"(?:\\.|[^"\\\n])*(?:"|$)'),
        ("k", r"\b(?:true|false|null)\b"),
        ("n", r"-?\b\d+(?:\.\d+)?(?:[eE][+-]?\d+)?\b"),
    ],
}
_LANGUAGES["glsl"] = _LANGUAGES["slang"]
_ALIASES = {"c": "cpp", "c++": "cpp", "h": "cpp", "hpp": "cpp", "hlsl": "slang", "py": "python", "ps1": "powershell",
            "pwsh": "powershell"}


def _compile(rules):
    # The raw-string rule uses a back reference, whose number depends on
    # its place; named groups for the rules keep the count predictable.
    pattern = ""
    groups = 0
    for name, source in rules:
        groups += 1
        source = source.replace(r"\1", "\\" + str(groups + 1))
        pattern += ("|" if pattern else "") + f"(?P<{name}>{source})"
        groups += re.compile(source.replace("\\" + str(groups + 1), "x")).groups
    return re.compile(pattern, re.M)


_PATTERNS = {name: _compile(rules) for name, rules in _LANGUAGES.items()}


def language_of(path):
    name = path.rsplit("/", 1)[-1]
    if name == "CMakeLists.txt":
        return "cmake"
    return {"cpp": "cpp", "h": "cpp", "hpp": "cpp", "c": "cpp", "slang": "slang", "cmake": "cmake",
            "ps1": "powershell", "py": "python", "json": "json", "gltf": "json"}.get(name.rsplit(".", 1)[-1], "")


def highlight(text, language):
    """A list with the HTML of every line of `text`."""
    pattern = _PATTERNS.get(_ALIASES.get(language, language))
    pieces = []
    if pattern is None:
        pieces.append(("", text))
    else:
        at = 0
        for match in pattern.finditer(text):
            if match.end() == match.start():
                continue
            pieces.append(("", text[at:match.start()]))
            pieces.append((match.lastgroup, match.group()))
            at = match.end()
        pieces.append(("", text[at:]))
    lines = [""]
    for kind, piece in pieces:
        for number, part in enumerate(piece.split("\n")):
            if number:
                lines.append("")
            if part:
                part = html.escape(part)
                lines[-1] += f'<span class="{kind}">{part}</span>' if kind else part
    return lines

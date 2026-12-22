"""Checks a hand-written SVG drawing and prepares it to stand inside a page.

A diagram is part of the page, not a picture beside it: only so can it use
the book's font and turn dark with the page. In return it must not bring
anything that reaches beyond itself. Allowed are shapes and text, placed by
numbers and coloured by the classes of book.css. Not allowed: styles,
scripts, links, embedded pictures, and ids, which would clash in the print
version, where every diagram stands in one file.
"""
import html
import re
import xml.etree.ElementTree as ElementTree

WIDTH = 440           # every drawing is this wide, so that all labels have one size

_SVG = "{http://www.w3.org/2000/svg}"
_SHAPES = {"svg", "g", "path", "line", "polyline", "polygon", "circle", "ellipse", "rect", "text", "tspan"}
_PLACES = {"viewBox", "d", "points", "x", "y", "x1", "y1", "x2", "y2", "cx", "cy", "r", "rx", "ry", "width", "height",
           "dx", "dy", "transform", "opacity", "fill-opacity"}
# What a class may be, and what it means: see "Diagrams" in docs/book/README.md.
CLASSES = set("view light normal quiet faint line thin dash wash solid paper small strong slant middle end".split())


class DiagramError(Exception):
    pass


def to_markup(source, description):
    """The drawing as HTML, with `description` for people who cannot see it."""
    if "<!" in re.sub(r"<!--.*?-->", "", source, flags=re.S):
        raise DiagramError("a diagram has no DOCTYPE and no entities")
    try:
        root = ElementTree.fromstring(source.encode("utf-8"))
    except ElementTree.ParseError as error:
        raise DiagramError(f"is not well-formed: {error}") from None
    if root.tag != _SVG + "svg":
        raise DiagramError("is not an SVG drawing")
    box = re.fullmatch(r"0 0 (\d+) (\d+)", root.get("viewBox", ""))
    if not box or int(box.group(1)) != WIDTH or not int(box.group(2)):
        raise DiagramError(f"viewBox must be '0 0 {WIDTH} height'")
    return (f'<svg viewBox="{box.group()}" role="img" aria-label="{html.escape(description)}">' +
            _inside(root, 0) + "</svg>")


def _inside(element, depth):
    out = [html.escape(element.text or "", quote=False)]
    for child in element:
        out.append(_element(child, depth + 1))
        out.append(html.escape(child.tail or "", quote=False))
    return "".join(out)


def _element(element, depth):
    name = str(element.tag).replace(_SVG, "")
    if name not in _SHAPES or name == "svg":
        raise DiagramError(f"<{name}> is not allowed")
    if depth > 20:
        raise DiagramError("nested too deeply")
    attributes = ""
    for key, value in element.attrib.items():
        if key == "class":
            unknown = set(value.split()) - CLASSES
            if unknown:
                raise DiagramError(f"unknown class '{sorted(unknown)[0]}'")
        elif key == "fill":                      # only where the colour itself is the subject
            if not re.fullmatch(r"#[0-9a-f]{6}", value):
                raise DiagramError(f"fill '{value}' is not of the form #rrggbb")
        elif key not in _PLACES:
            raise DiagramError(f"attribute '{key}' is not allowed")
        elif re.search(r"[^\w\s.,()+-]", value):
            raise DiagramError(f"{key} '{value}' is not a place")
        attributes += f' {key}="{html.escape(value)}"'
    return f"<{name}{attributes}>{_inside(element, depth)}</{name}>"

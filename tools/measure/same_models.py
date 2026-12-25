"""Does a change to the loader leave alone what it makes of a file, and what it says about it?

    python tools/measure/same_models.py before=build/before now=build/linux-release
    python tools/measure/same_models.py before=build/before now=build/linux-release --below assets <folder> --damaged 3000

Loads every glTF file below assets/ (or below other folders) with model_sums of two builds, in three ways each, and once more
with the people of the people.txt beside it, if there is one. Compares all it prints: a sum for each part of a model, and every
warning and refusal word for word. Times are left out. --damaged: also so many copies of our small scenes, each with a few
things in it changed by chance, the same ones every time. Before the change:

    mkdir build/before; cp -a build/linux-release/model_sums build/before/

Needs no graphics card. On Linux: scripts/dev.sh shell python3 -B tools/measure/same_models.py ...
"""
import argparse
import copy
import json
import random
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
# Small, and together they have what the loader knows: skins, keys, glass, leaves, water, places by the thousand.
TO_DAMAGE = ["skin_scene", "skin_scene_posed", "moving_scene", "moving_lamps", "test_scene", "shadow_scene", "path_scene", "reference/clear", "reference/panes", "reference/glass",
             "reference/leaves", "reference/lamps", "reference/metals", "pool/pool", "yard/yard"]
NUMBERS = [0, 1, 2, 3, 4, 7, 0.5, -1, -0.5, 1.5, 255, 1000, 65535, 4294967295, 1e10, 1e30, -1e30, 1e999]
WORDS = ["", "x", "SCALAR", "VEC2", "VEC3", "VEC4", "MAT4", "CUBICSPLINE", "STEP", "rotation", "translation", "scale", "weights", "MASK", "BLEND"]
FACTORS = {"ior": ["ior"], "transmission": ["transmissionFactor"], "volume": ["thicknessFactor", "attenuationDistance"], "specular": ["specularFactor"], "clearcoat": ["clearcoatFactor"],
           "diffuse_transmission": ["diffuseTransmissionFactor"], "sheen": [], "iridescence": ["iridescenceFactor"], "anisotropy": ["anisotropyStrength"], "dispersion": ["dispersion"],
           "emissive_strength": ["emissiveStrength"], "unlit": []}


def places(data, found=None):
    """Every value in a file, as (what holds it, its key there)."""
    found = [] if found is None else found
    for key in list(data) if isinstance(data, dict) else range(len(data)):
        found.append((data, key))
        if isinstance(data[key], (dict, list)):
            places(data[key], found)
    return found


def damage(data, chance):
    """Changes a few things. The parts of a file have equal chances, or nearly all changes would hit its list of accessors."""
    for _ in range(chance.choice([1, 1, 2, 4])):
        part = chance.choice([k for k in data if data[k]] or ["asset"])
        holder, key = chance.choice(places(data[part])) if isinstance(data.get(part), (dict, list)) else (data, part)
        value, what = holder[key], chance.random()
        if what < 0.15:
            del holder[key]
        elif what < 0.3 and isinstance(holder, list):
            holder.insert(key, copy.deepcopy(value))
        elif what < 0.45 and data.get("materials"):
            name = chance.choice(list(FACTORS))
            material = chance.choice(data["materials"])
            if isinstance(material, dict) and isinstance(material.setdefault("extensions", {}), dict):
                material["extensions"]["KHR_materials_" + name] = {f: chance.choice([0, 0.01, 0.5, 1, 1.5, 7]) for f in FACTORS[name]}
                if chance.random() < 0.2:
                    data["extensionsRequired"] = ["KHR_materials_" + name]
        elif isinstance(value, (int, float)):
            holder[key] = chance.choice([*NUMBERS, value + 1, value - 1, value * 2])
        elif isinstance(value, str):
            holder[key] = chance.choice(WORDS)
        else:
            other = chance.choice(places(data))
            holder[key] = copy.deepcopy(other[0][other[1]])


def damaged(count, folder):
    """Makes the damaged copies, beside copies of the files that they name."""
    chance, files = random.Random(1), []
    for number in range(count):
        name = TO_DAMAGE[number % len(TO_DAMAGE)]
        source = ROOT / "assets/models" / (name + ".gltf")
        data, to = json.loads(source.read_text(encoding="utf-8")), folder / source.stem
        if number < len(TO_DAMAGE):
            to.mkdir(parents=True)
            for uri in {x["uri"] for x in data.get("buffers", []) + data.get("images", []) if "uri" in x and not x["uri"].startswith("data:")}:
                (to / uri).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy(source.parent / uri, to / uri)
        damage(data, chance)
        files.append(to / f"{number}.gltf")
        files[-1].write_text(json.dumps(data).replace("Infinity", "1e999"), encoding="utf-8")
    return files


def said(program, files, textures):
    """What a build says about each file in each way."""
    textures.mkdir(parents=True)
    done = subprocess.run([str(program), str(textures), *map(str, files)], cwd=textures.parent, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    text = re.sub(r"\b\d+ ms", "- ms", done.stdout.decode("utf-8", "replace"))
    text = re.sub(r"(textures for the GPU: ).*", r"\1...", text)          # model_sums.cpp knows when these are chance
    # Threads look at the pictures. After the first one that is missing they stop, and how many of the others somebody has complained about by then is chance.
    text = re.sub(r"(\[error\] cannot read image ').*(': .*\n)(?:\[error\] cannot read image .*\n)*", r"\1...\2", text)
    if done.returncode:
        sys.exit(f"{program}: exit code {done.returncode} after\n{text[-1500:]}")
    return re.findall(r"(?:.*\n)*?(?:loaded|refused): .*\n", text)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("versions", nargs=2, metavar="NAME=FOLDER")
    parser.add_argument("--below", nargs="*", type=Path, default=[ROOT / "assets"], help="folders with glTF files")
    parser.add_argument("--damaged", type=int, default=0, help="so many damaged copies of our small scenes")
    parser.add_argument("--out", type=Path, default=ROOT / "build/measure/same-models")
    asked = parser.parse_args()
    out = asked.out.resolve()
    shutil.rmtree(out, ignore_errors=True)
    files = sorted(f for folder in asked.below for kind in ("*.gltf", "*.glb") for f in folder.resolve().rglob(kind))
    files += damaged(asked.damaged, out / "damaged")
    answers = []
    for version in asked.versions:
        name, _, folder = version.partition("=")
        program = Path(folder).resolve() / ("model_sums.exe" if sys.platform == "win32" else "model_sums")
        answers.append(said(program, files, out / name / "textures"))
        (out / name / "said.txt").write_text("".join(answers[-1]), encoding="utf-8")
    different = [(a, b) for a, b in zip(*answers) if a != b]
    for a, b in different[:5]:
        print(f"---- {asked.versions[0]}\n{a}---- {asked.versions[1]}\n{b}")
    refused = sum("\nrefused: " in a for a in answers[0])
    print(f"{len(files)} files: {len(answers[0]) - refused} times loaded, {refused} times refused, {len(different)} times different. All of it: {out}")
    return 0 if not different and len(answers[0]) == len(answers[1]) >= 3 * len(files) else 1


if __name__ == "__main__":
    sys.exit(main())

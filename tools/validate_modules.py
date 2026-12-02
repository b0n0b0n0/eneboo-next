#!/usr/bin/env python3
"""Validate the portable Eneboo module bundle.

This deliberately validates resources without executing QSA or loading Qt
widgets. It is safe to run in CI and on the source machine.
"""

from __future__ import annotations

import argparse
import sys
import xml.etree.ElementTree as ET
from pathlib import Path


REQUIRED_RESOURCE_DIRS = ("forms", "tables", "scripts")


def text(element: ET.Element | None) -> str:
    return (element.text or "").strip() if element is not None else ""


def validate(root: Path) -> list[str]:
    errors: list[str] = []
    modules = sorted(path for path in root.iterdir() if path.is_dir())
    declared: dict[str, tuple[Path, list[str]]] = {}

    for module_dir in modules:
        manifests = sorted(module_dir.glob("*.mod"))
        if len(manifests) != 1:
            errors.append(f"{module_dir.name}: expected one .mod, found {len(manifests)}")
            continue

        manifest = manifests[0]
        try:
            # Legacy Eneboo manifests often omit the XML encoding declaration
            # while still containing ISO-8859-1 text.
            raw_manifest = manifest.read_bytes()
            try:
                document = ET.ElementTree(ET.fromstring(raw_manifest))
            except ET.ParseError:
                document = ET.ElementTree(ET.fromstring(raw_manifest.decode("iso-8859-1")))
        except (ET.ParseError, OSError, UnicodeDecodeError) as exc:
            errors.append(f"{manifest}: invalid XML: {exc}")
            continue

        module = document.getroot()
        name = text(module.find("name"))
        if not name:
            errors.append(f"{manifest}: missing <name>")
            continue
        if name != module_dir.name:
            errors.append(f"{manifest}: name {name!r} does not match directory {module_dir.name!r}")

        dependencies = [text(item) for item in module.findall("./dependencies/dependency")]
        declared[name] = (manifest, dependencies)

        for resource_dir in REQUIRED_RESOURCE_DIRS:
            if not (module_dir / resource_dir).is_dir():
                errors.append(f"{name}: missing {resource_dir}/ directory")

        for suffix in (".qs", ".ui", ".mtd"):
            if not any(module_dir.rglob(f"*{suffix}")):
                errors.append(f"{name}: no {suffix} resources found")

    for name, (manifest, dependencies) in declared.items():
        for dependency in dependencies:
            if dependency not in declared:
                errors.append(f"{manifest}: dependency {dependency!r} is not present")

    return errors


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("root", nargs="?", type=Path, default=Path("modules"))
    args = parser.parse_args()

    if not args.root.is_dir():
        print(f"module root does not exist: {args.root}", file=sys.stderr)
        return 2

    errors = validate(args.root)
    if errors:
        print("module validation failed:")
        print("\n".join(f"- {error}" for error in errors))
        return 1

    print(f"validated {len([path for path in args.root.iterdir() if path.is_dir()])} modules")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

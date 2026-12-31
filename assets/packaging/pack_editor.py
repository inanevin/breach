"""Synchronize editor assets, SDK and runtime binaries using CMake's manifest.

    python assets/packaging/pack_editor.py --manifest _build/packaging/Debug/sdk_build.json
    python assets/packaging/pack_editor.py --help

This file is a part of breach_engine: https://github.com/inanevin/breach
Copyright [2025-] Inan Evin

Breach is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, version 3 of the License.

Breach is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Breach. If not, see <https://www.gnu.org/licenses/>.

As an additional permission under section 7 of GPLv3, the copyright
holders grant the Breach Game Linking Exception, version 1.0,
in GAME-LINKING-EXCEPTION.md.
"""

import argparse
from dataclasses import asdict
import filecmp
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import subprocess
import sys
import tarfile
import zipfile
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "utils"))

from build_info import ensure_build_info


HEADER_SUFFIXES = {".h", ".hpp", ".hxx", ".inl", ".ipp", ".inc", ".def"}
SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx"}
LICENSE_NAMES = {"license", "license.txt", "license-mit.txt", "copying", "copying.txt", "notice", "copyright"}


def file_hash(path):
    digest = hashlib.sha256()

    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)

    return digest.hexdigest()


def file_crc(path):
    result = 0

    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            result = zlib.crc32(block, result)

    return result


def writable(path):
    if path.exists():
        path.chmod(path.stat().st_mode | stat.S_IWRITE)


def unlink_if_exists(path):
    if path.exists() or path.is_symlink():
        writable(path)
        path.unlink()


def codesign_verify(path):
    result = subprocess.run(
        ["codesign", "--verify", "--strict", str(path)],
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        check=False,
    )
    return result.returncode == 0


def is_adhoc_signed(path):
    display = subprocess.run(
        ["codesign", "-dv", str(path)],
        capture_output=True,
        text=True,
        check=False,
    )

    if display.returncode != 0 or "Signature=adhoc" not in (display.stderr + display.stdout):
        return False

    return codesign_verify(path)


def codesign_adhoc(path):
    result = subprocess.run(
        ["codesign", "--force", "--sign", "-", str(path)],
        capture_output=True,
        text=True,
        check=False,
    )

    if result.returncode != 0:
        details = (result.stderr or result.stdout).strip()
        raise OSError(f"codesign failed for {path}: {details}")


def is_link_or_reparse(path):
    if path.is_symlink():
        return True

    reparse_flag = getattr(stat, "FILE_ATTRIBUTE_REPARSE_POINT", 0)

    if reparse_flag:
        return bool(getattr(path.lstat(), "st_file_attributes", 0) & reparse_flag)

    return False


def validate_destination(root, path):
    if not path.resolve().is_relative_to(root.resolve()):
        raise ValueError(f"SDK destination escapes its bundle: {path}")

    if path.exists() and is_link_or_reparse(path):
        raise ValueError(f"SDK packaging does not follow links or junctions: {path}")


def existing_files(root):
    files = []
    directories = []
    validate_destination(root.parent, root)

    for directory, names, filenames in os.walk(root, followlinks=False):
        current = Path(directory)

        for name in names:
            child = current / name

            if is_link_or_reparse(child):
                raise ValueError(f"SDK packaging does not follow links or junctions: {child}")

            directories.append(child)

        for name in filenames:
            child = current / name

            if is_link_or_reparse(child):
                raise ValueError(f"SDK packaging does not follow links or junctions: {child}")

            files.append(child)

    return files, directories


def synchronize(root, desired, archive):
    files, directories = existing_files(root)
    copied = 0
    removed = 0

    for relative, source in desired.items():
        relative_path = PurePosixPath(relative)

        if relative_path.is_absolute() or ".." in relative_path.parts or ":" in relative or "\\" in relative:
            raise ValueError(f"invalid SDK destination: {relative}")

        destination = root / relative
        destination.parent.mkdir(parents=True, exist_ok=True)
        needs_exec = False

        if isinstance(source, Path):
            unchanged = destination.is_file() and filecmp.cmp(source, destination, shallow=False)
            needs_exec = os.name != "nt" and bool(source.stat().st_mode & (stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH))
        elif isinstance(source, zipfile.ZipInfo):
            unchanged = destination.is_file() and destination.stat().st_size == source.file_size and file_crc(destination) == source.CRC
        elif isinstance(source, tarfile.TarInfo):
            needs_exec = os.name != "nt" and bool(source.mode & (stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH))
            if destination.is_file() and destination.stat().st_size == source.size:
                with archive.extractfile(source) as input_stream:
                    data = input_stream.read()
                unchanged = destination.read_bytes() == data
            else:
                data = None
                unchanged = False
        else:
            unchanged = destination.is_file() and destination.read_bytes() == source

        if not unchanged:
            # Unlink before writing so macOS Mach-O binaries get a fresh inode
            # instead of invalidating the kernel's cached vnode cs_blob.
            unlink_if_exists(destination)

            if isinstance(source, Path):
                shutil.copyfile(source, destination)
            elif isinstance(source, zipfile.ZipInfo):
                with archive.open(source) as input_stream, destination.open("wb") as output_stream:
                    shutil.copyfileobj(input_stream, output_stream)
            elif isinstance(source, tarfile.TarInfo):
                if data is None:
                    with archive.extractfile(source) as input_stream:
                        data = input_stream.read()
                destination.write_bytes(data)
            else:
                destination.write_bytes(source)

            copied += 1

        if needs_exec:
            mode = destination.stat().st_mode

            if (mode & stat.S_IXUSR) == 0:
                destination.chmod(mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

        if relative.startswith("breach_sdk/include/"):
            mode = destination.stat().st_mode

            if mode & (stat.S_IWUSR | stat.S_IWGRP | stat.S_IWOTH):
                destination.chmod(mode & ~(stat.S_IWUSR | stat.S_IWGRP | stat.S_IWOTH))

    for path in files:
        if path.relative_to(root).as_posix() not in desired:
            writable(path)
            path.unlink()
            removed += 1

    for path in reversed(directories):
        if not any(path.iterdir()):
            path.rmdir()

    return copied, removed


def sdk_config(settings, definitions, options, flags):
    root = "${_breach_sdk_root}"
    libraries = [f"{root}/lib/{Path(path).name}" for path in settings["dependency_libraries"]]
    libraries.extend(settings["system_libraries"])
    opt_strip = r"[/\-](?:O[a-zA-Z0-9-]+|GL-?|Zi|ZI|Z7|g(?:[0-3]|dwarf-[0-9]+)?)"
    replacements = {
        "VERSION": ".".join(str(settings["build_info"][field]) for field in ("major", "minor", "patch")),
        "BUILD_ID": settings["build_info"]["build_id"],
        "CONFIGURATION": settings["configuration"],
        "CONFIGURATION_UPPER": settings["configuration"].upper(),
        "COMPILER_ID": settings["compiler_id"],
        "COMPILER_VERSION": settings["compiler_version"],
        "POINTER_SIZE": str(settings["pointer_size"]),
        "ARCHITECTURE": settings["architecture"],
        "OSX_DEPLOYMENT_TARGET": settings.get("osx_deployment_target", ""),
        "TOOLSET": settings["toolset"],
        "WINDOWS_SDK": settings["windows_sdk"],
        "MSVC_RUNTIME": settings["msvc_runtime"],
        "CORE_LIBRARY": Path(settings["core_import_library"]).name,
        "EDITOR_LIBRARY": Path(settings["editor_import_library"]).name,
        "INCLUDE_DIRECTORIES": ";".join(f"{root}/{path}" for path in settings["include_directories"]),
        "DEFINITIONS": ";".join(definitions).replace('"', '\\"'),
        "OPTIONS": ";".join(option for option in options if not re.fullmatch(opt_strip, option)).replace('"', '\\"'),
        "LIBRARIES": ";".join(libraries),
        **{key.upper(): re.sub(
            rf"(?<!\S){opt_strip}(?=\s|$)" if key.startswith("cxx_")
            else r"(?i)(?<!\S)[/\-](?:DEBUG(?::\S+)?|INCREMENTAL(?::\S+)?|OPT:\S+|LTCG(?::\S+)?)(?=\s|$)",
            "", value).strip() for key, value in flags.items()},
    }
    contents = Path(__file__).with_name("BreachConfig.cmake.in").read_text(encoding="utf-8")

    for key, value in replacements.items():
        contents = contents.replace(f"@{key}@", value)

    return contents.encode("utf-8")


def package(manifest):
    settings = json.loads(manifest.read_text(encoding="utf-8"))
    platform = settings.get("platform", "windows")
    source_root = Path(settings["source_root"]).resolve()
    output_root = Path(settings["output_root"]).resolve()
    frameworks_root = Path(settings.get("frameworks_root", settings["output_root"])).resolve()
    assets_root = output_root / "assets"
    info = ensure_build_info(source_root / "build_info.txt")

    if asdict(info) != settings["build_info"]:
        raise ValueError("build_info.txt changed since configuration; rerun CMake and rebuild before packaging")

    definitions = list(dict.fromkeys(line for line in manifest.with_name("definitions.txt").read_text().splitlines() if line))
    options = list(dict.fromkeys(line for line in manifest.with_name("options.txt").read_text().splitlines() if line))
    flag_names = ("cxx_flags", "cxx_config_flags", "shared_linker_flags", "shared_linker_config_flags", "exe_linker_flags", "exe_linker_config_flags")
    flags = dict(zip(flag_names, manifest.with_name("flags.txt").read_text().splitlines(), strict=True))
    cmake_source = source_root / "assets/packaging/cmake"
    distribution_doc = json.loads((cmake_source / "distribution.json").read_text(encoding="utf-8"))
    distribution = distribution_doc[platform] if platform in distribution_doc else distribution_doc
    archive_path = cmake_source / distribution["archive"]

    if file_hash(archive_path) != distribution["sha256"]:
        raise ValueError(f"portable CMake checksum mismatch: {archive_path}")

    desired = {}

    for source, target in settings["headers"]:
        directory = Path(source)
        suffixes = HEADER_SUFFIXES | SOURCE_SUFFIXES if target == "include/brc" else HEADER_SUFFIXES

        if not directory.is_dir():
            raise FileNotFoundError(f"SDK header directory is missing: {directory}")

        for path in sorted(directory.rglob("*")):
            if path.is_file() and (path.suffix.lower() in suffixes or path.name.lower() in LICENSE_NAMES):
                desired[f"{target}/{path.relative_to(directory).as_posix()}"] = path

    sdk_libraries = list(settings["dependency_libraries"])

    if platform == "windows":
        sdk_libraries = [settings["core_import_library"], settings["editor_import_library"], *sdk_libraries]
    else:
        for required_lib in (settings["core_import_library"], settings["editor_import_library"]):
            if not Path(required_lib).is_file():
                raise FileNotFoundError(f"SDK library is missing; build core/editor first: {required_lib}")

    for source in sdk_libraries:
        path = Path(source)

        if not path.is_file():
            raise FileNotFoundError(f"SDK library is missing; build core/editor first: {path}")

        desired[f"lib/{path.name}"] = path

    runtime_files = [Path(source) for source in settings["runtime_files"] if source]

    for path in runtime_files:
        if not path.is_file():
            raise FileNotFoundError(f"SDK runtime file is missing; build core/editor first: {path}")

    for name in ("LICENSE", "GAME-LINKING-EXCEPTION.md"):
        desired[f"licenses/{name}"] = source_root / name

    for directory in (source_root / "breach_core/deps").iterdir():
        if directory.is_dir():
            for path in directory.iterdir():
                if path.is_file() and path.name.lower() in LICENSE_NAMES:
                    desired[f"licenses/{directory.name}/{path.name}"] = path

    for name in ("FTL.TXT", "GPLv2.TXT"):
        desired[f"licenses/freetype-2.14.3/{name}"] = source_root / "breach_core/deps/freetype-2.14.3/docs" / name

    agent_source = source_root / "assets/packaging/agent"

    if agent_source.is_dir():
        agent_digest = hashlib.sha256()

        for path in sorted(agent_source.rglob("*")):
            if path.is_file() and path.name != ".DS_Store":
                rel = path.relative_to(agent_source).as_posix()
                desired[f"agent/{rel}"] = path
                agent_digest.update(rel.encode("utf-8"))
                agent_digest.update(b"\0")
                agent_digest.update(path.read_bytes())
                agent_digest.update(b"\0")

        desired["agent/content_hash.txt"] = (agent_digest.hexdigest() + "\n").encode("utf-8")

    mcp_executable = settings.get("mcp_executable")

    if mcp_executable:
        mcp_path = Path(mcp_executable)

        if not mcp_path.is_file():
            raise FileNotFoundError(f"MCP executable is missing; build breach_mcp first: {mcp_path}")

        desired[f"tools/mcp/{mcp_path.name}"] = mcp_path

    desired["build_info.txt"] = info.serialize().encode("utf-8")
    desired["cmake/BreachConfig.cmake"] = sdk_config(settings, definitions, options, flags)
    desired["src/game_plugin_entry.cpp"] = Path(__file__).with_name("game_plugin_entry.cpp")
    metadata = {key: settings[key] for key in (
        "platform", "build_info", "configuration", "generator", "architecture", "osx_deployment_target", "pointer_size",
        "compiler_id", "compiler_version", "toolset", "toolset_version", "windows_sdk", "msvc_runtime", "debug_information_format",
    ) if key in settings}
    metadata.update({"sdk_format": 1, "cmake_version": distribution["version"], "definitions": definitions, "options": options, "flags": flags})
    desired["build_settings.json"] = (json.dumps(metadata, indent=4) + "\n").encode("utf-8")

    prefix_parts = PurePosixPath(distribution["prefix"]).parts

    def finalize_desired_and_sync(archive):
        for source in desired.values():
            if isinstance(source, Path) and not source.is_file():
                raise FileNotFoundError(f"SDK input is missing: {source}")

        output_root.mkdir(parents=True, exist_ok=True)
        bundle_desired = {f"breach_sdk/{relative}": source for relative, source in desired.items()}

        for path in (source_root / "assets").rglob("*"):
            if path.is_file() and "__pycache__" not in path.parts and path.name != ".DS_Store":
                relative = path.relative_to(source_root / "assets").as_posix()

                if relative.startswith("packaging/agent/"):
                    continue

                if relative.startswith("packaging/cmake/") and (relative.endswith(".zip") or relative.endswith(".tar.gz")):
                    continue

                bundle_desired[relative] = path

        bundle_desired["packaging/templates/plugin/.clang-format"] = source_root / ".clang-format"
        return synchronize(assets_root, bundle_desired, archive)

    if archive_path.suffix == ".zip":
        with zipfile.ZipFile(archive_path) as archive:
            for entry in archive.infolist():
                path = PurePosixPath(entry.filename)

                if path.is_absolute() or ".." in path.parts or path.parts[:len(prefix_parts)] != prefix_parts:
                    raise ValueError(f"unexpected path in portable CMake archive: {entry.filename}")

                if not entry.is_dir():
                    relative = PurePosixPath(*path.parts[len(prefix_parts):])
                    desired[f"tools/cmake/{relative.as_posix()}"] = entry

            copied, removed = finalize_desired_and_sync(archive)
    else:
        with tarfile.open(archive_path, "r:gz") as archive:
            for entry in archive.getmembers():
                if not entry.isfile():
                    continue

                path = PurePosixPath(entry.name)

                if path.is_absolute() or ".." in path.parts:
                    raise ValueError(f"unexpected path in portable CMake archive: {entry.name}")

                if path.parts[:len(prefix_parts)] != prefix_parts:
                    continue

                relative = PurePosixPath(*path.parts[len(prefix_parts):])
                rel_str = relative.as_posix()

                if rel_str == "bin/cmake" or rel_str.startswith("share/") or rel_str.startswith("doc/cmake/"):
                    desired[f"tools/cmake/{rel_str}"] = entry

            copied, removed = finalize_desired_and_sync(archive)

    if platform == "windows":
        for name in ("common", "editor_defaults", "editor_templates", "editor_scaffold", "editor", "breach_sdk"):
            legacy = output_root / name
            validate_destination(output_root, legacy)

            if legacy.is_dir():
                _, deleted = synchronize(legacy, {}, None)
                legacy.rmdir()
                removed += deleted

    frameworks_root.mkdir(parents=True, exist_ok=True)

    for source in runtime_files:
        destination = frameworks_root / source.name
        validate_destination(frameworks_root, destination)

        if source.resolve() == destination.resolve():
            continue

        needs_resign = platform == "macos" and source.suffix == ".dylib" and not is_adhoc_signed(source)

        if needs_resign:
            src_stat = source.stat()
            unchanged = destination.is_file() and destination.stat().st_mtime_ns == src_stat.st_mtime_ns and is_adhoc_signed(destination)
        else:
            unchanged = destination.is_file() and filecmp.cmp(source, destination, shallow=False)

        if not unchanged:
            unlink_if_exists(destination)
            shutil.copyfile(source, destination)
            if os.name != "nt" and (source.stat().st_mode & (stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)):
                destination.chmod(destination.stat().st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)
            if needs_resign:
                codesign_adhoc(destination)
                os.utime(destination, ns=(src_stat.st_atime_ns, src_stat.st_mtime_ns))
            copied += 1

    game_bundle = settings.get("game_bundle")

    if game_bundle:
        game_bundle_src = Path(game_bundle)

        if not game_bundle_src.is_dir():
            raise FileNotFoundError(f"Game bundle is missing; build breach_game first: {game_bundle_src}")

        game_bundle_dst = output_root / game_bundle_src.name
        game_desired = {}

        for path in sorted(game_bundle_src.rglob("*")):
            if path.is_file() and path.name != ".DS_Store":
                game_desired[path.relative_to(game_bundle_src).as_posix()] = path

        bundle_copied, bundle_removed = synchronize(game_bundle_dst, game_desired, None)
        copied += bundle_copied
        removed += bundle_removed

    print(f"Breach editor {info.major}.{info.minor}.{info.patch} ({info.build_id}, {settings['configuration']}): "
          f"{copied} copied, {removed} removed; {assets_root}")


def main(argv=None):
    parser = argparse.ArgumentParser(description="Synchronize editor assets, SDK and runtime binaries using CMake build settings.")
    parser.add_argument("--manifest", required=True, type=Path, help="CMake-generated packaging/<configuration>/sdk_build.json")
    args = parser.parse_args(argv)

    try:
        package(args.manifest.resolve())
    except (OSError, ValueError, KeyError, zipfile.BadZipFile, tarfile.TarError) as error:
        print(f"Editor packaging: {error}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())

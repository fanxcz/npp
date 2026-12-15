"""Export a new ESP32-S3 IDF project from a validated GPIO sequence."""
import argparse
import json
from pathlib import Path
import re
import shutil

PINS = (4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21)


def source(model):
    if not isinstance(model, dict) or set(model) != {"schema", "pins", "cycles", "watchdog", "steps"} or model["schema"] != 1:
        raise ValueError("invalid project schema")
    pins, cycles, watchdog, steps = (model[k] for k in ("pins", "cycles", "watchdog", "steps"))
    if (not isinstance(pins, list) or not 1 <= len(pins) <= 8 or
            any(type(p) is not int or p not in PINS for p in pins) or len(set(pins)) != len(pins)):
        raise ValueError("choose 1–8 distinct supported example pins")
    if type(cycles) is not int or not 1 <= cycles <= 100 or type(watchdog) is not bool:
        raise ValueError("invalid repetition count or watchdog flag")
    if not isinstance(steps, list) or not 1 <= len(steps) <= 32:
        raise ValueError("choose 1–32 steps")
    for step in steps:
        if not isinstance(step, dict):
            raise ValueError("invalid step")
        if step.get("op") == "write":
            if set(step) != {"op", "pin", "high"} or type(step["pin"]) is not int or step["pin"] not in pins or type(step["high"]) is not bool:
                raise ValueError("invalid GPIO write")
        elif step.get("op") == "delay":
            if set(step) != {"op", "ms"} or type(step["ms"]) is not int or not 1 <= step["ms"] <= 2000:
                raise ValueError("delay must be 1–2000 ms")
        else:
            raise ValueError("unknown step operation")
    lines = ["// Generated N++ source. Verify board pinout before connecting hardware.",
             "import std.gpio", "import std.tasks"]
    if watchdog:
        lines.append("import std.watchdog")
    lines += ["", "fn run() {"]
    for pin in pins:
        lines += [f"    let configured_{pin}: bool = gpio_output({pin})",
                  f"    if !configured_{pin} {{", "        return", "    }",
                  f"    gpio_write({pin}, false)"]
    if watchdog:
        lines += ["    let watched: bool = watchdog_subscribe()", "    if !watched {",
                  "        return", "    }"]
    lines += ["    let mut i: u64 = 0", f"    while i < {cycles} {{"]
    for step in steps:
        if step["op"] == "write":
            level = "true" if step["high"] else "false"
            lines.append(f"        gpio_write({step['pin']}, {level})")
        else:
            lines.append(f"        tasks_sleep({step['ms']})")
            if watchdog:
                lines.append("        watchdog_feed()")
    lines += ["        i = i + 1", "    }"]
    lines += [f"    gpio_write({pin}, false)" for pin in pins]
    if watchdog:
        lines.append("    watchdog_unsubscribe()")
    return "\n".join(lines + ["}", ""])


TOP = """cmake_minimum_required(VERSION 3.20)
if(NOT DEFINED ENV{NPP_SDK_ROOT})
    message(FATAL_ERROR "Set NPP_SDK_ROOT to the N++ installation or source root")
endif()
set(NPP_IDF_SDK "$ENV{NPP_SDK_ROOT}/native/idf")
set(EXTRA_COMPONENT_DIRS "@{NPP_IDF_SDK}/components/npp_sdk")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(@NAME@)
if(NOT IDF_TARGET STREQUAL "esp32s3")
    message(FATAL_ERROR "This template requires esp32s3")
endif()
"""
MAIN = """if(NOT DEFINED ENV{NPP_COMPILER})
    message(FATAL_ERROR "Set NPP_COMPILER to the host npp executable")
endif()
set(source "@{CMAKE_CURRENT_LIST_DIR}/main.npp")
set(generated "@{CMAKE_CURRENT_BINARY_DIR}/firmware.c")
file(GLOB sdk_modules "@{NPP_IDF_SDK}/stdlib/*.npp")
idf_component_register(SRCS main.c "@{generated}" PRIV_REQUIRES npp_sdk)
add_custom_command(OUTPUT "@{generated}"
    COMMAND "@{CMAKE_COMMAND}" "-DNPP_COMPILER=$ENV{NPP_COMPILER}"
            "-DINPUT=@{source}" "-DOUTPUT=@{generated}"
            "-DNPP_STD_DIR=@{NPP_IDF_SDK}/stdlib" -P "@{CMAKE_CURRENT_LIST_DIR}/emit.cmake"
    DEPENDS "@{source}" @{sdk_modules} "$ENV{NPP_COMPILER}" "@{CMAKE_CURRENT_LIST_DIR}/emit.cmake"
    VERBATIM)
"""
EMIT = """execute_process(COMMAND "@{CMAKE_COMMAND}" -E env "NPP_STD_DIR=@{NPP_STD_DIR}"
    "@{NPP_COMPILER}" emit-embedded-c "@{INPUT}"
    OUTPUT_VARIABLE generated RESULT_VARIABLE status)
if(NOT status EQUAL 0)
    message(FATAL_ERROR "N++ generation failed")
endif()
file(WRITE "@{OUTPUT}" "@{generated}")
"""
TOP, MAIN, EMIT = (s.replace("@{", "$" + "{") for s in (TOP, MAIN, EMIT))


def export_project(destination, name, model):
    return export_source_project(destination, name, source(model), model, "program.json")


def export_source_project(destination, name, code, model, model_filename):
    if not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9_]{0,47}", name):
        raise ValueError("project name must be lowercase ASCII, digits and underscores")
    if model_filename not in ("program.json", "graph.json"):
        raise ValueError("invalid model filename")
    target = Path(destination).absolute()
    if target.exists() or target.is_symlink() or not target.parent.is_dir():
        raise ValueError("choose a new directory inside an existing parent")
    files = {
        "CMakeLists.txt": TOP.replace("@NAME@", name),
        "main/CMakeLists.txt": MAIN,
        "main/emit.cmake": EMIT,
        "main/main.npp": code,
        "main/main.c": "void npp_fw_run(void);\nvoid app_main(void) { npp_fw_run(); }\n",
        "sdkconfig.defaults": "CONFIG_ESPTOOLPY_FLASHSIZE_4MB=y\nCONFIG_PARTITION_TABLE_SINGLE_APP_LARGE=y\nCONFIG_FREERTOS_HZ=1000\n",
        model_filename: json.dumps(model, indent=2) + "\n",
        ".gitignore": "/build/\n/sdkconfig\n/sdkconfig.old\n/managed_components/\n/backups/\n",
        "BUILD.bat": '@echo off\r\nsetlocal\r\ncd /d "%~dp0"\r\nif not defined NPP_COMPILER exit /b 1\r\nif not defined NPP_SDK_ROOT exit /b 1\r\nif not defined IDF_PATH exit /b 1\r\nidf.py set-target esp32s3 || exit /b 1\r\nidf.py build\r\nexit /b %errorlevel%\r\n',
        "README.md": "# " + name + "\n\nGenerated ESP32-S3 development project. Verify pinout, voltage and connected loads. Activate ESP-IDF, set NPP_COMPILER and NPP_SDK_ROOT, run BUILD.bat or idf.py set-target esp32s3 followed by idf.py build. Simulate main/main.npp first. No automatic flashing. Back up the full flash before manual flashing.\n",
    }
    target.mkdir()
    try:
        for relative, content in files.items():
            path = target / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open("x", encoding="utf-8", newline="") as stream:
                stream.write(content)
    except Exception:
        shutil.rmtree(target)
        raise
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--name", required=True)
    args = parser.parse_args()
    with args.model.open("rb") as stream:
        raw = stream.read(65537)
    if len(raw) > 65536:
        parser.error("model too large")
    print(export_project(args.destination, args.name, json.loads(raw)))


if __name__ == "__main__":
    main()

"""Export environment-specific USB and OTA images after a successful build."""
Import("env")

from pathlib import Path
import shutil


def build_define(name):
    defines = env.ParseFlags(env.get("BUILD_FLAGS", []))["CPPDEFINES"]
    for define in defines:
        if isinstance(define, (list, tuple)) and define[0] == name:
            return str(define[1]).replace('\\"', '"').strip('"')
    raise RuntimeError("Missing build definition: " + name)


def export_firmware(source, target, env):
    build = Path(env.subst("$BUILD_DIR"))
    program = env.subst("$PROGNAME")
    app = build / (program + ".bin")
    factory = build / (program + ".factory.bin")
    app_bytes = app.read_bytes()
    factory_bytes = factory.read_bytes()
    offset = int(env.subst("$ESP32_APP_OFFSET") or "0x10000", 0)
    if factory_bytes[offset:offset + len(app_bytes)] != app_bytes:
        raise RuntimeError("Factory image does not contain the current application")

    folder = Path(env.subst("$PROJECT_DIR")) / "firmware"
    folder.mkdir(exist_ok=True)
    stem = "{}_{}_V{}".format(build_define("SOURCE_NAME"), env.subst("$PIOENV"),
                              build_define("FIRMWARE_VERSION"))
    # .bin includes bootloader/partitions; .bin.ota is the application only.
    for original, suffix in ((factory, ".bin"), (app, ".bin.ota")):
        destination = folder / (stem + suffix)
        temporary = destination.with_name(destination.name + ".tmp")
        shutil.copyfile(original, temporary)
        temporary.replace(destination)
        print("Firmware exported: " + str(destination))


# buildprog also runs on an up-to-date build, restoring deleted exports.
env.AddPostAction("buildprog", export_firmware)
env.AlwaysBuild("buildprog")

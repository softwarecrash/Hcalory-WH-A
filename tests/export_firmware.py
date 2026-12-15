"""Host checks for exported file names, contents and stale-factory rejection."""
from pathlib import Path
import runpy
import tempfile


class BuildEnv:
    def __init__(self, root, name):
        self.root, self.name, self.callback = root, name, None

    def subst(self, value):
        return {"$BUILD_DIR": str(self.root / self.name), "$PROGNAME": "firmware",
                "$PROJECT_DIR": str(self.root), "$PIOENV": self.name,
                "$ESP32_APP_OFFSET": "0x10000"}[value]

    def get(self, name, default):
        return []

    def ParseFlags(self, flags):
        return {"CPPDEFINES": [("SOURCE_NAME", '\\"Hcalory-WH-A\\"'),
                               ("FIRMWARE_VERSION", '\\"0.1.0\\"')]}

    def AddPostAction(self, target, callback):
        assert target == "buildprog"
        self.callback = callback

    def AlwaysBuild(self, target):
        assert target == "buildprog"


with tempfile.TemporaryDirectory() as directory:
    root = Path(directory)
    for name in ("hosyond_4", "esp32_c3_supermini"):
        env = BuildEnv(root, name)
        build = root / name
        build.mkdir()
        app = b"current application " + name.encode()
        (build / "firmware.bin").write_bytes(app)
        factory = b"\xff" * 0x10000 + app
        (build / "firmware.factory.bin").write_bytes(factory)
        runpy.run_path(str(Path(__file__).parents[1] / "tools/export_firmware.py"),
                       init_globals={"env": env, "Import": lambda name: None})
        env.callback([], [], env)
        stem = root / "firmware" / ("Hcalory-WH-A_" + name + "_V0.1.0")
        assert Path(str(stem) + ".bin").read_bytes() == factory
        ota = Path(str(stem) + ".bin.ota")
        assert ota.read_bytes() == app
        ota.unlink()
        env.callback([], [], env)
        assert ota.read_bytes() == app
        (build / "firmware.bin").write_bytes(b"newer application")
        try:
            env.callback([], [], env)
            raise AssertionError("Stale factory image accepted")
        except RuntimeError:
            pass
        assert ota.read_bytes() == app
print("Firmware export checks passed")

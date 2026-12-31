import os
import pathlib
import subprocess
import sys

import pytest

ROOT = pathlib.Path(__file__).resolve().parents[3]
BIN_DIR = ROOT / "out" / "build" / "bin"
APP_EXE = BIN_DIR / "PrismView.exe"
TEST_EXE = BIN_DIR / "pv_tests.exe"
GEN_SCRIPT = ROOT / "scripts" / "Tests" / "python" / "generate_test_assets.py"

QT_ENV = os.environ.copy()
QT_DIR = os.environ.get("PV_QT_DIR", r"E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64")
QT_ENV["PATH"] = os.path.join(QT_DIR, "bin") + os.pathsep + QT_ENV.get("PATH", "")


def test_build_artifacts_exist():
    assert APP_EXE.is_file(), f"Missing executable: {APP_EXE}"
    assert (BIN_DIR / "pv_core.dll").is_file(), "Missing pv_core.dll next to executable"
    assert TEST_EXE.is_file(), f"Missing C++ test binary: {TEST_EXE}"


def test_cpp_engine_and_glb_animation(tmp_path):
    subprocess.run([sys.executable, str(GEN_SCRIPT), str(tmp_path)], check=True)
    glb = tmp_path / "animated_cube.glb"
    assert glb.is_file()
    res = subprocess.run([str(TEST_EXE), str(glb)], env=QT_ENV, capture_output=True, text=True)
    assert res.returncode == 0, f"pv_tests failed:\n{res.stdout}\n{res.stderr}"
    assert "ALL C++ TESTS PASSED" in res.stdout


def test_app_startup_and_model_load_smoke(tmp_path):
    subprocess.run([sys.executable, str(GEN_SCRIPT), str(tmp_path)], check=True)
    glb = tmp_path / "animated_cube.glb"
    res = subprocess.run(
        [str(APP_EXE), "--smoke-quit-ms", "1200", str(glb)],
        env=QT_ENV,
        capture_output=True,
        text=True,
        timeout=20,
    )
    assert res.returncode == 0, f"App smoke run failed (rc={res.returncode}):\n{res.stdout}\n{res.stderr}"


def test_screenshot_of_unloadable_model_exits_with_error(tmp_path):
    bad = tmp_path / "bad.glb"
    bad.write_bytes(b"not a model")
    shot = tmp_path / "shot.png"
    res = subprocess.run(
        [str(APP_EXE), "--screenshot", str(shot), str(bad)],
        env=QT_ENV,
        capture_output=True,
        text=True,
        timeout=30,
    )
    assert res.returncode == 1
    assert not shot.exists()

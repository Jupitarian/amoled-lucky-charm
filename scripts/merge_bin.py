Import("env")
import os
import subprocess

def merge_bin(source, target, env):
    build_dir = env.subst("$BUILD_DIR")
    merged_path = os.path.join(build_dir, "firmware_merged.bin")
    bootloader = os.path.join(build_dir, "bootloader.bin")
    partitions = os.path.join(build_dir, "partitions.bin")
    firmware = os.path.join(build_dir, "firmware.bin")

    framework_dir = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
    boot_app0 = os.path.join(framework_dir, "tools", "partitions", "boot_app0.bin")

    uploader = env.subst("$UPLOADER")
    if not all(os.path.exists(p) for p in [bootloader, partitions, firmware]):
        print("merge_bin: skipping (missing build artifacts)")
        return

    base_cmd = [env.subst("$PYTHONEXE"), uploader] if uploader.endswith(".py") else [uploader]
    cmd = base_cmd + [
        "--chip", "esp32s3",
        "merge-bin",
        "-o", merged_path,
        "--flash-mode", "dio",
        "--flash-freq", "80m",
        "--flash-size", "16MB",
        "0x0", bootloader,
        "0x8000", partitions,
    ]
    if os.path.exists(boot_app0):
        cmd.extend(["0xe000", boot_app0])
    cmd.extend(["0x10000", firmware])

    print("Generating merged firmware:", merged_path)
    res = subprocess.run(cmd, check=False)
    if res.returncode == 0 and os.path.exists(merged_path):
        print("Merged firmware ready:", merged_path, f"({os.path.getsize(merged_path)} bytes)")

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_bin)

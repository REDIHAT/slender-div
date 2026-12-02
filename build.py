import os
import shutil

Import("env")


def merge_firmware_bin(source, target, env):
    platform = env.PioPlatform()
    esptool_dir = platform.get_package_dir("tool-esptoolpy")
    esptool_py = os.path.join(esptool_dir, "esptool.py")

    flash_mode = env.BoardConfig().get("build.flash_mode", "dio")
    flash_freq = "80m"
    flash_size = env.GetProjectOption("custom_flash_size", "4MB")
    merged_name = env.GetProjectOption(
        "custom_merged_name", f"{env.subst('$PIOENV')}-merged.bin"
    )

    firmware_dir = os.path.join(env.subst("$PROJECT_DIR"), "firmware")
    os.makedirs(firmware_dir, exist_ok=True)
    out_path = os.path.join(firmware_dir, merged_name)
    build_merged = os.path.join(env.subst("$BUILD_DIR"), merged_name)

    cmd_parts = [
        f'"{env.subst("$PYTHONEXE")}"',
        f'"{esptool_py}"',
        "--chip esp32 merge_bin",
        f"-o \"{build_merged}\"",
        f"--flash_mode {flash_mode}",
        f"--flash_freq {flash_freq}",
        f"--flash_size {flash_size}",
    ]

    for offset, img_path in env.get("FLASH_EXTRA_IMAGES", []):
        cmd_parts.append(f'{offset} "{env.subst(img_path)}"')

    app_offset = env.subst("$ESP32_APP_OFFSET") or "0x10000"
    cmd_parts.append(f'{app_offset} "{target[0].get_abspath()}"')

    cmd = " ".join(cmd_parts)
    print(f"[merge_bin] Building {merged_name} (flash_size={flash_size})...")
    rc = env.Execute(cmd)
    if rc != 0:
        raise RuntimeError(f"esptool merge_bin failed with exit code {rc}")

    shutil.copy2(build_merged, out_path)
    print(f"[merge_bin] Saved {out_path} ({os.path.getsize(out_path)} bytes)")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", merge_firmware_bin)

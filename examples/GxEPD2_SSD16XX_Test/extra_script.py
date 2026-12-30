Import("env")

from pathlib import Path

project_dir = Path(env.subst("$PROJECT_DIR"))
flags = []

image_dir = project_dir / "image"
if (image_dir / "gray_image.h").exists():
    flags.append("-I" + str(image_dir))

video_dir = project_dir / "video"
if (video_dir / "video_bw_info.h").exists() or (video_dir / "video_gray_info.h").exists():
    flags.append("-I" + str(video_dir))

if flags:
    env.Append(BUILD_FLAGS=flags)

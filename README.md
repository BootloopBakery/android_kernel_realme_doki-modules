# Realme 10 4G kernel modules

This repository tracks the `common/mindone` directory used for RMX3630 (doki)
with Android 17 and the 6.18.32 GKI. It includes the MediaTek drivers, panel
and camera changes, device trees, and Kleaf targets.

The starting point is [iasnezhkov/android_kernel_ikko_mindone at f1c11ffec](https://github.com/iasnezhkov/android_kernel_ikko_mindone/tree/f1c11ffec4aa3261df50c4ce9b7d5c431923572c).
Use that revision for the rest of `common` and replace its `mindone` directory
with this checkout. See the [upstream workspace instructions](publish/docs/BUILD.md)
and [GKI inputs](gki-base.json) for the matching Android kernel build environment.

For individual modules, run from the configured Kleaf workspace.

```sh
BUILD_NUMBER=16990439 tools/bazel build --config=stamp \
  --override_module="zlib=$PWD/common/mindone/ci/zlib_module" \
  --jobs=12 //common/mindone/modules:mediatek_drm \
  //common/mindone/modules:imgsensor_isp6s
```

The [prebuilt tree](https://github.com/BootloopBakery/android_device_realme_doki-kernel)
contains the kernel image, ramdisk and vendor modules used for ROM builds.
The [doki project](https://github.com/BootloopBakery/doki) tracks the Android
manifest, supplementary board files and individual patches.

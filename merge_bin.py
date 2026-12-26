# After a build, joins the bootloader, partition table and program into one
# image, firmware_merged.bin, that can be flashed at address 0 in a single step.
Import('env')

APP_BIN = '$BUILD_DIR/${PROGNAME}.bin'
MERGED_BIN = '$BUILD_DIR/${PROGNAME}_merged.bin'
BOARD_CONFIG = env.BoardConfig()


def merge_bin(source, target, env):
    # The extra images are the bootloader, partition table and boot_app0.
    flash_images = env.Flatten(env.get('FLASH_EXTRA_IMAGES', [])) + ['$ESP32_APP_OFFSET', APP_BIN]
    env.Execute(' '.join([
        '$PYTHONEXE', '$OBJCOPY',
        '--chip', BOARD_CONFIG.get('build.mcu', 'esp32'),
        'merge_bin',
        '--flash_size', BOARD_CONFIG.get('upload.flash_size', '4MB'),
        '--flash_mode', BOARD_CONFIG.get('build.flash_mode', 'dio'),
        '--flash_freq', '${__get_board_f_flash(__env__)}',
        '-o', MERGED_BIN,
    ] + flash_images))


env.AddPostAction(APP_BIN, merge_bin)

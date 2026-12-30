# Upload and erase pre-action of the "original" environments. There GPIO12 is the radio RESET line, often still high when the
# ESP32 is reset into download mode: the flash is then strapped to 1.8 V and writing fails. Force 3.3 V through the RTC
# register RTC_CNTL_SDIO_CONF (XPD_SDIO_REG, TIEH, FORCE, default DREFs). Volatile: no eFuse is written.
# board_upload.before_reset = no-reset keeps the chip, and the register, for the upload that follows.
# The erase target ignores board_upload.*, so it gets the same flag here.
Import("env")


def force_3v3(source, target, env):
    if not env.subst("$UPLOAD_PORT"):
        env.AutodetectUploadPort()
    if env.Execute('$UPLOADER --chip esp32 --port "$UPLOAD_PORT" --no-stub --after no-reset write-mem 0x3ff48074 0x82e00000'):
        env.Exit(1)


env.AddPreAction("upload", force_3v3)
env.AddPreAction("erase", force_3v3)
env.Append(ERASEFLAGS=["--before", "no-reset"])

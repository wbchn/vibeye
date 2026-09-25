from pathlib import Path

Import("env")


header = (
    Path(env.subst("$PROJECT_LIBDEPS_DIR"))
    / env.subst("$PIOENV")
    / "TFT_eSPI"
    / "Processors"
    / "TFT_eSPI_ESP32_C3.h"
)

old = "#define SPI_PORT SPI2_HOST"
new = "#define SPI_PORT 2 // ESP32-C3 register index for SPI2"

if not header.exists():
    raise RuntimeError(f"TFT_eSPI ESP32-C3 header not found: {header}")

source = header.read_text()
if new not in source:
    if source.count(old) != 1:
        raise RuntimeError(f"Unexpected TFT_eSPI SPI_PORT definition in {header}")
    header.write_text(source.replace(old, new, 1))
    print(f"Patched TFT_eSPI ESP32-C3 SPI_PORT in {header}")

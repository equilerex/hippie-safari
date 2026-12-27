# Packs box-page/ into one gzipped page and writes it as a C array, so it is part of the firmware.
Import("env")
import os
import subprocess

root = env["PROJECT_DIR"]
folder = os.path.join(root, ".pio", "generated")
subprocess.run(["node", os.path.join(root, "scripts", "box", "bundle-page.mjs"), os.path.join(folder, "FilesPage.h")], check=True)
env.Append(CPPPATH=[folder])

import os
import platform
import shutil
import sys

def CopyCoralManaged():
    print("Running CopyDotNet.py")
    if not (len(sys.argv) == 2 and (sys.argv[1] == "Debug" or sys.argv[1] == "Debug-AS" or sys.argv[1] == "Release")):
        print(f"Invalid argument: '{sys.argv[1] if len(sys.argv) > 1 else 'null'}'\nValid arguments are 'Debug', 'Debug-AS' or 'Release'\n")
        exit(1)

    Config = sys.argv[1]
    SharkDir = os.environ.get("SHARK_DIR")
    DotNetDir = f"{SharkDir}/Shark-Editor/DotNet"
    CoralDir = f"{SharkDir}/Shark/dependencies/Coral/Build/{Config}"
    CoreDir = f"{SharkDir}/bin/{Config}-{platform.system().lower()}/Shark-ScriptCore"

    if (not os.path.exists(DotNetDir)):
        os.makedirs(DotNetDir)

    def _copyfile(name, extension, src_dir, dst_dir):
        src = f"{src_dir}/{name}{extension}"
        dst = f"{dst_dir}/{name}{extension}"
        try:
            shutil.copyfile(src, dst)
            print(f"copied {src} -> {dst}")
        except Exception as e:
            print(e)

    fileExtensions = [".runtimeconfig.json", ".deps.json", ".dll", ".pdb"]

    for extension in fileExtensions:
        _copyfile("Coral.Managed", extension, CoralDir, DotNetDir)

    for extension in fileExtensions:
        _copyfile("Shark-ScriptCore", extension, CoreDir, DotNetDir)

if __name__ == "__main__":
    CopyCoralManaged()

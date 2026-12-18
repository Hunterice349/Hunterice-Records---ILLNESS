#!/usr/bin/env python3
"""Static safety checks for the Windows VST3 installer configuration."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = (ROOT / "installer/ILLNESS.iss").read_text(encoding="utf-8")

def require(fragment: str, description: str) -> None:
    if fragment not in SCRIPT:
        print(f"FAIL: {description}")
        sys.exit(1)

# Install the complete JUCE bundle into the user-selected directory.
for fragment, description in (
    ('DefaultDirName={commoncf}\\VST3', "standard VST3 default location"),
    ("DisableDirPage=no", "directory selection remains available"),
    ("UsePreviousAppDir=yes", "upgrade remembers the previous install location"),
    ("PrivilegesRequired=admin", "elevated installation for protected VST3 locations"),
    ("ArchitecturesInstallIn64BitMode=x64", "64-bit Windows install mode"),
    ("ArchitecturesAllowed=x64", "reject unsupported non-x64 Windows systems"),
    ('Source: "..\\build\\ILLNESS_artefacts\\Release\\VST3\\*"', "copy source is the built VST3 bundle"),
    ('DestDir: "{app}"', "copy into selected destination"),
    ("Flags: recursesubdirs createallsubdirs ignoreversion", "copy all bundle subdirectories and resources"),
    ("Uninstallable=yes", "uninstaller is generated"),
    ("CloseApplications=yes", "close host applications before replacing plugin files"),
    ("ExtractFileDrive(WizardDirValue)", "validate selected drive"),
    ("DirExists(DriveRoot + ", "reject a missing or unavailable drive"),
    ("wpSelectDir", "validate destination before installation"),
):
    require(fragment, description)

# Do not add broad cleanup rules that could delete unrelated user files or projects.
for forbidden in ("[UninstallDelete]", "Type: filesandordirs", "del /s /q", "RemoveDir("):
    if forbidden in SCRIPT:
        print(f"FAIL: unsafe broad deletion directive found: {forbidden}")
        sys.exit(1)

print("PASS: Windows installer destination, bundle-copy, upgrade and uninstall safety audit")

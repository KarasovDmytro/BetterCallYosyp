#!/usr/bin/env bash
# One-time system setup (needs sudo). Run it yourself: ./scripts/install-deps.sh
set -euo pipefail
sudo apt update
sudo apt install -y git-lfs unzip xdg-user-dirs libvulkan1 vulkan-tools mesa-vulkan-drivers
git lfs install
echo "Done. Next: download UE 5.8 for Linux and unzip to ~/UnrealEngine (see docs/SETUP.md)."

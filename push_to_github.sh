#!/bin/sh
# Push the itel-it5031-usb-webcam repo to GitHub.
#
# PREREQUISITE (one-time): your fine-grained PAT must have
#   Repository access: All repositories (or include itel-it5031-usb-webcam)
#   Permissions -> Contents: Read and write
# Fix it at: https://github.com/settings/personal-access-tokens
#
# Usage:
#   export GH_TOKEN='your token here'
#   ./push_to_github.sh
set -e
: "${GH_TOKEN:?Set GH_TOKEN first: export GH_TOKEN='...'}"
cd "$(dirname "$0")"
git push "https://NurMohammadDuari:${GH_TOKEN}@github.com/NurMohammadDuari/itel-it5031-usb-webcam.git" main
echo "Done: https://github.com/NurMohammadDuari/itel-it5031-usb-webcam"
# SECURITY: this token was pasted into chat - revoke it after use.

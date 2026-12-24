#!/usr/bin/env bash
# Repository settings for github.com/poyrazbahcivan/furrow. Run by hand after the first push:
#   bash ops/github_polish.sh
# Needs: gh auth login. The social preview (docs/img/social-light.png) is uploaded by hand in
# Settings > General > Social preview; GitHub has no API for it.
set -euo pipefail
REPO=poyrazbahcivan/furrow

gh repo edit "$REPO" \
  --description "Open-source autonomy retrofit for hydrostatic riding mowers: RTK + EKF, coverage planning, independent safety supervisor, model-checked." \
  --enable-wiki=false --enable-projects=false \
  --add-topic autonomous-vehicles,robotics,lawn-mower,rtk-gnss,kalman-filter,ekf,path-planning,coverage-path-planning \
  --add-topic pure-pursuit,functional-safety,iso-13849,model-checking,esp32-s3,stm32,lora,embedded,kicad,skidl,webassembly,open-hardware

# Private vulnerability reporting (SECURITY.md points to it).
gh api -X PUT "repos/$REPO/private-vulnerability-reporting"

# Release with notes.
gh release create v0.1.0 --repo "$REPO" --title "Furrow v0.1.0" --notes-file docs/releases/v0.1.0.md \
  docs/film/furrow-console-dark.webm docs/film/furrow-console-light.webm \
  docs/pdf/furrow-paper.pdf docs/pdf/datasheet.pdf docs/pdf/poster.pdf docs/pdf/deck.pdf

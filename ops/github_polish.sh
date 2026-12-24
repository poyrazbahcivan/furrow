#!/usr/bin/env bash
# Creates github.com/poyrazbahcivan/furrow as a PRIVATE repository (standing rule: every repo starts
# private until Poyraz says otherwise), pushes main, and applies the repository settings:
#   bash ops/github_polish.sh
# Needs: gh auth login. The social preview (docs/img/social-light.png) is uploaded by hand in
# Settings > General > Social preview; GitHub has no API for it.
set -euo pipefail
REPO=poyrazbahcivan/furrow

# Create private and push, unless the repo already exists.
# HTTPS through gh's login, so a custom SSH config cannot get in the way.
gh repo view "$REPO" >/dev/null 2>&1 || gh repo create "$REPO" --private
[ "$(gh repo view "$REPO" --json visibility -q .visibility)" = "PRIVATE" ] || echo "note: $REPO is not private"
URL="https://github.com/$REPO.git"
git remote get-url origin >/dev/null 2>&1 && git remote set-url origin "$URL" || git remote add origin "$URL"
gh auth setup-git
git push -u origin main

gh repo edit "$REPO" \
  --description "Open-source autonomy retrofit for hydrostatic riding mowers: RTK + EKF, coverage planning, independent safety supervisor, model-checked." \
  --enable-wiki=false --enable-projects=false \
  --add-topic autonomous-vehicles,robotics,lawn-mower,rtk-gnss,kalman-filter,ekf,path-planning,coverage-path-planning \
  --add-topic pure-pursuit,functional-safety,iso-13849,model-checking,esp32-s3,stm32,lora,embedded,kicad,skidl,webassembly,open-hardware

# Private vulnerability reporting (SECURITY.md points to it). GitHub offers it on public repos
# only, so it is switched on when the repo goes public.
if [ "$(gh repo view "$REPO" --json visibility -q .visibility)" = "PUBLIC" ]; then
  gh api -X PUT "repos/$REPO/private-vulnerability-reporting"
fi

# Release with notes.
gh release create v0.1.0 --repo "$REPO" --title "Furrow v0.1.0" --notes-file docs/releases/v0.1.0.md \
  docs/film/furrow-console-dark.webm docs/film/furrow-console-light.webm \
  docs/pdf/furrow-paper.pdf docs/pdf/datasheet.pdf docs/pdf/poster.pdf docs/pdf/deck.pdf

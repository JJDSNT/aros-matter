#!/bin/bash
# Moved to ~/aros-sdk/tools/precodacy.sh (2026-12-12): the pre-PR Codacy check
# serves every AROS upstream PR. This keeps old references working.
exec bash "$HOME/aros-sdk/tools/precodacy.sh" "$@"

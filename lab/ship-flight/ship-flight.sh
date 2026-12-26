#!/bin/sh
# SPDX-License-Identifier: GPL-2.0-or-later
# Lets you fly your ship in the running game (Linux, macOS).
cd "$(dirname "$0")" || exit 1
exec python3 ship_flight.py "$@"

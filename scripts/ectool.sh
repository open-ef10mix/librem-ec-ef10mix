#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only

set -e
cargo build --release --manifest-path tool/Cargo.toml
if [ "$#" -gt 0 ]; then
    sudo tool/target/release/purism_ectool "$@"
fi

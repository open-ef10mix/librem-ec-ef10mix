#! /usr/bin/env bash
set -eo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/.." # repository root

# shellcheck disable=SC2016
find src -name '*.[ch]' -print0 | \
	xargs -0 -I '{}' \
		bash -c 'printf "%s\t%s\n" "$(echo -n "{}" | sha256sum | head -c 4)" "{}"' | \
	sort

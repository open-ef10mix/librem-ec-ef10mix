#! /usr/bin/env bash
set -eo pipefail

# Start or end a GitLab CI job log section
# https://docs.gitlab.com/ci/jobs/job_logs/#create-custom-collapsible-sections
gitlab_ci_section() {
	local startend="$1"	# 'start' or 'end'
	local name="$2"		# Section name - alphanumerics and -._ only
	local startheading="$3" # For 'start', the heading line.  For 'end', empty

	echo -e "\e[0Ksection_$startend:$(date +%s):$name\r\e[0K$startheading"
}

gitlab_ci_start_section() {
	local name="$1"
	local heading="$2"
	gitlab_ci_section start "$name" "$heading"
}

gitlab_ci_end_section() {
	local name="$1"
	gitlab_ci_section end "$name"
}

EC_BOARDS=(librem_14 librem_16)

BUILD_BOARDS=("$@")
if [ "${#BUILD_BOARDS[@]}" -eq 0 ]; then
	BUILD_BOARDS=("${EC_BOARDS[@]}")
fi

# In CI the repo should be clean, but running locally to test will fail if the
# repo isn't clean - the */ec*.rom wildcard below relies on only finding one
# build version
make clean

for BUILD_BOARD in "${BUILD_BOARDS[@]}"; do
	gitlab_ci_start_section "build_$BUILD_BOARD" "Build $BUILD_BOARD"
	echo "=== Build: $BUILD_BOARD ==="
	make BOARD="purism/$BUILD_BOARD" -j"$(nproc)"
	# CI artifact directories are capitalized; e.g. Librem_14_EC.
	# The ISO build job relies on this.
	rm -rf "${BUILD_BOARD^}_EC"
	mkdir -p "${BUILD_BOARD^}_EC"
	mv "./build/purism/$BUILD_BOARD"/*/ec*.rom "${BUILD_BOARD^}_EC/"
	echo
	echo
	gitlab_ci_end_section "build_$BUILD_BOARD"
done

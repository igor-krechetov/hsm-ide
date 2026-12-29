#!/usr/bin/env bash
# Run the unit tests of an already built HSM_IDE_COVERAGE=ON tree and write an lcov/genhtml report.
# Usage: unit_coverage.sh <build_dir> <source_dir>
set -euo pipefail

build_dir="$(cd "$1" && pwd)"
source_dir="$(cd "$2" && pwd)"
out="$build_dir/coverage"
html="$out/html"

rm -rf "$out"
mkdir -p "$out"

lcov --quiet --directory "$build_dir" --zerocounters
# Baseline with zero counts for every compiled file, including ones no test executes.
lcov --quiet --capture --initial --directory "$build_dir" --base-directory "$source_dir" \
     --rc lcov_branch_coverage=0 --ignore-errors gcov,source --output-file "$out/base.info"

set +e
"$source_dir/scripts/test/ubuntu/test.sh" "$build_dir" "$source_dir"
test_rc=$?
set -e

lcov --quiet --directory "$build_dir" --base-directory "$source_dir" --capture \
     --rc lcov_branch_coverage=0 --ignore-errors gcov,source --output-file "$out/tests.info"
lcov --quiet --rc lcov_branch_coverage=0 --add-tracefile "$out/base.info" --add-tracefile "$out/tests.info" \
     --output-file "$out/all.info"
# Measure only src/; drop generated Qt files that can still land under it.
lcov --quiet --extract "$out/all.info" "$source_dir/src/*" --output-file "$out/src.info"
lcov --quiet --remove "$out/src.info" '*_autogen*' '*/moc_*' '*/ui_*.h' '*/qrc_*' \
     --output-file "$out/coverage.info"

genhtml --quiet --title "hsm-ide unit-test coverage" --output-directory "$html" "$out/coverage.info"
lcov --summary "$out/coverage.info" 2>&1 | grep -E 'lines|functions'
echo "HTML report: $html/index.html"

exit $test_rc

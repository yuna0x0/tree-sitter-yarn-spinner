#!/bin/sh
# Fetch the Yarn Spinner sources at the commit in REF and build the two
# reference programs. Needs git and the .NET SDK (8 or later).
set -eu
cd "$(dirname "$0")"

ref=$(cat REF)
src=work/YarnSpinner

if [ ! -d "$src/.git" ]; then
  mkdir -p work
  git init -q "$src"
  git -C "$src" remote add origin https://github.com/YarnSpinnerTool/YarnSpinner.git
fi
if [ "$(git -C "$src" rev-parse -q --verify HEAD || true)" != "$ref" ]; then
  git -C "$src" fetch -q --depth 1 origin "$ref"
  git -C "$src" checkout -q --detach FETCH_HEAD
fi

# The programs use no workloads. This skips the lookup, which fails when
# the workload manifests of an SDK are incomplete.
export MSBuildEnableWorkloadResolver=false

build() {
  out=$(dotnet build -c Release --nologo -o "work/$1" "$1") || {
    echo "$out"
    exit 1
  }
}

build antlr
build markup

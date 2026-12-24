#!/usr/bin/env bash
# Can the scripts and the workflows be read? shellcheck and actionlint look closer where they are installed.
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."
used=(bash python3)
while IFS= read -r -d '' file; do bash -n "$file"; done < <(git ls-files -z --cached --others --exclude-standard -- '*.sh')
git ls-files -z -- '*.py' | xargs -0 python3 -I -c '
import ast, sys
for name in sys.argv[1:]: ast.parse(open(name, encoding="utf-8").read(), name)'
if python3 -c 'import yaml' 2>/dev/null; then
    python3 -c '
import glob, sys, yaml
for name in glob.glob(".github/workflows/*.yml"):
    if not yaml.safe_load(open(name, encoding="utf-8")).get("jobs"): sys.exit("check_scripts: " + name + " has no jobs")'
    used+=(yaml)
fi
if command -v shellcheck >/dev/null; then
    git ls-files -z --cached --others --exclude-standard -- '*.sh' | xargs -0 shellcheck -S warning
    used+=(shellcheck)
fi
if command -v actionlint >/dev/null; then actionlint; used+=(actionlint); fi
echo "scripts and workflows can be read (${used[*]})"

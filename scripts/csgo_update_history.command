#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
echo "Hydra 上线前至 2018 年底"
python3 csgo_update_history.py --refresh
echo
echo "年度统计（2017 全年起）"
python3 csgo_update_history.py --after 0 --through 2023

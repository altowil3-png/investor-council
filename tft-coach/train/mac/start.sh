#!/bin/sh
# ฝึก AI TFT บน Mac: sh start.sh [จำนวนชั่วโมง]
cd "$(dirname "$0")" || exit 1
if [ "$(uname)" = Darwin ] && ! xcode-select -p >/dev/null 2>&1; then xcode-select --install; echo "กดติดตั้งในหน้าต่างที่เด้งขึ้นมา รอจนเสร็จ แล้วรันคำสั่งเดิมอีกครั้ง"; exit 1; fi
if [ ! -x venv/bin/python ]; then
  echo "เตรียมเครื่องครั้งแรก ใช้เวลาไม่กี่นาที"; P=""
  for c in python3.13 python3.12 python3.11 python3.10 python3; do command -v $c >/dev/null 2>&1 && { P=$c; break; }; done
  [ -n "$P" ] || { echo "ไม่พบ Python ติดตั้งจาก python.org ก่อน"; exit 1; }
  "$P" -m venv venv && venv/bin/python -m pip install -q --upgrade pip && venv/bin/python -m pip install -q torch numpy || { rm -rf venv; echo "ติดตั้งไม่สำเร็จ ส่งข้อความด้านบนให้ Claude"; exit 1; }
fi
PYTHON="$PWD/venv/bin/python"; export PYTHON
make PYTHON="$PYTHON" build/libtft.so || { echo "สร้างตัวเกมไม่สำเร็จ ส่งข้อความด้านบนให้ Claude"; exit 1; }
if command -v caffeinate >/dev/null 2>&1; then exec caffeinate -is "$PYTHON" train/loop.py "${1:-24}"; else exec "$PYTHON" train/loop.py "${1:-24}"; fi

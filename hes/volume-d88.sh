#!/bin/bash
set -eu
cd "$(dirname "$0")/../upstream"
export PATH="$PWD/../private/bin:/opt/homebrew/opt/llvm/bin:$PATH"
export HES_REV=${HES_REV:-88}
[[ "$HES_REV" == 88 || "$HES_REV" == 89 || "$HES_REV" == 90 || "$HES_REV" == 91 || "$HES_REV" == 92 || "$HES_REV" == 93 || "$HES_REV" == 94 || "$HES_REV" == 95 || "$HES_REV" == 96 || "$HES_REV" == 97 || "$HES_REV" == 98 || "$HES_REV" == 99 || "$HES_REV" == 100 || "$HES_REV" == 101 || "$HES_REV" == 102 || "$HES_REV" == 103 || "$HES_REV" == 104 || "$HES_REV" == 107 || "$HES_REV" == 108 || "$HES_REV" == 110 || "$HES_REV" == 111 || "$HES_REV" == 112 || "$HES_REV" == 113 || "$HES_REV" == 114 || "$HES_REV" == 115 || "$HES_REV" == 116 || "$HES_REV" == 117 || "$HES_REV" == 118 || "$HES_REV" == 119 || "$HES_REV" == 120 || "$HES_REV" == 121 || "$HES_REV" == 122 || "$HES_REV" == 124 || "$HES_REV" == 125 || "$HES_REV" == 126 || "$HES_REV" == 127 || "$HES_REV" == 128 || "$HES_REV" == 129 || "$HES_REV" == 130 || "$HES_REV" == 131 || "$HES_REV" == 132 || "$HES_REV" == 133 || "$HES_REV" == 134 || "$HES_REV" == 135 || "$HES_REV" == 136 || "$HES_REV" == 137 || "$HES_REV" == 138 || "$HES_REV" == 139 || "$HES_REV" == 141 || "$HES_REV" == 142 || "$HES_REV" == 143 || "$HES_REV" == 144 || "$HES_REV" == 145 || "$HES_REV" == 146 || "$HES_REV" == 147 || "$HES_REV" == 148 || "$HES_REV" == 149 || "$HES_REV" == 150 || "$HES_REV" == 151 || "$HES_REV" == 152 || "$HES_REV" == 153 || "$HES_REV" == 154 || "$HES_REV" == 155 || "$HES_REV" == 156 || "$HES_REV" == 157 || "$HES_REV" == 159 || "$HES_REV" == 164 || "$HES_REV" == 165 || "$HES_REV" == 166 || "$HES_REV" == 167 || "$HES_REV" == 168 || "$HES_REV" == 169 || "$HES_REV" == 170 || "$HES_REV" == 171 || "$HES_REV" == 172 || "$HES_REV" == 173 || "$HES_REV" == 174 || "$HES_REV" == 175 || "$HES_REV" == 176 || "$HES_REV" == 177 || "$HES_REV" == 178 || "$HES_REV" == 179 || "$HES_REV" == 180 || "$HES_REV" == 181 || "$HES_REV" == 182 || "$HES_REV" == 183 || "$HES_REV" == 184 || "$HES_REV" == 185 || "$HES_REV" == 186 || "$HES_REV" == 187 || "$HES_REV" == 188 || "$HES_REV" == 189 || "$HES_REV" == 190 || "$HES_REV" == 191 || "$HES_REV" == 192 || "$HES_REV" == 193 || "$HES_REV" == 194 || "$HES_REV" == 195 || "$HES_REV" == 196 || "$HES_REV" == 197 || "$HES_REV" == 198 || "$HES_REV" == 199 || "$HES_REV" == 200 || "$HES_REV" == 201 || "$HES_REV" == 202 || "$HES_REV" == 203 || "$HES_REV" == 204 || "$HES_REV" == 205 || "$HES_REV" == 206 || "$HES_REV" == 207 || "$HES_REV" == 208 || "$HES_REV" == 209 || "$HES_REV" == 210 || "$HES_REV" == 211 || "$HES_REV" == 212 || "$HES_REV" == 213 || "$HES_REV" == 214 || "$HES_REV" == 215 || "$HES_REV" == 216 || "$HES_REV" == 217 || "$HES_REV" == 218 || "$HES_REV" == 219 || "$HES_REV" == 220 || "$HES_REV" == 221 || "$HES_REV" == 222 || "$HES_REV" == 223 || "$HES_REV" == 224 || "$HES_REV" == 225 || "$HES_REV" == 226 || "$HES_REV" == 227 || "$HES_REV" == 228 || "$HES_REV" == 229 || "$HES_REV" == 230 || "$HES_REV" == 231 || "$HES_REV" == 232 || "$HES_REV" == 233 || "$HES_REV" == 234 || "$HES_REV" == 235 || "$HES_REV" == 236 || "$HES_REV" == 237 || "$HES_REV" == 238 || "$HES_REV" == 239 || "$HES_REV" == 240 || "$HES_REV" == 241 || "$HES_REV" == 242 || "$HES_REV" == 243 ]] || exit 1
w="$PWD/../private/d$HES_REV-work"
mkdir -p "$w"
if [[ "${HES_DATA_ROOT:-0}" == 1 ]]; then
  [[ "${HES_SYSTEM_ROOT:-0}" == 1 && "$HES_REV" == 121 ]]
  seed=data-od
  if [[ "${HES_AUTO_LOGIN:-0}" == 1 ]]; then seed=data-hes-login; fi
  if [[ "${HES_DESKTOP_AWAKE:-0}" == 1 ]]; then [[ "$seed" == data-hes-login ]]; seed=data-hes-awake; fi
  if [[ "${HES_DOCK_VISIBLE:-0}" == 1 ]]; then [[ "$seed" == data-hes-awake ]]; seed=data-hes-quiet; fi
  if python3.14 -c 'import json,sys; sys.exit(json.load(open(sys.argv[1]))["page_size"]!=16384)' "$w/kernel.json"; then
    export UNIXNU_PAGE_SIZE=16384
    cp "../private/hes16/$seed.dbr" "$w/root.img"
  else
    export UNIXNU_PAGE_SIZE=4096
    if [[ "${HES_OFFLINE_OD:-0}" == 1 ]]; then
      cp "../private/hes16/$seed.dbr" "$w/root.img"
    else
      cp ../private/hes-data/data.dbr "$w/root.img"
    fi
  fi
else
  cp "$w/root.dmg" "$w/root.img"
fi
export UNIXNU_UNIQUE_CHIP_ID=$(<../private/hes-d15/platform-seed)
extra=()
if [[ "${HES_DATA_ROOT:-0}" == 1 ]]; then
  python3.14 ../hes/scripts/hes-boot-addon.py "$w"
  extra+=(--gpu-addon "$w/bootshim.bin")
fi
python3.14 ../hes/scripts/hes-d88-manifest.py
python3.14 unixnu payload "${extra[@]}" --trust-cache "$w/trust.bin" --data-ramdisk "$w/root.img" -D "$w/hes" --kernel "$w/kernel.macho"
PYTHONPATH=../hes/scripts:scripts python3.14 - "$w" <<'PY'
import hes_lzma as ramdisk
import sys,pathlib
w=pathlib.Path(sys.argv[1])
src=next(pathlib.Path('out/hes').glob('*/*/payload/payload.img'))
ramdisk.encode(src,w/'packed')
print('packed bytes',(w/'packed').stat().st_size)
PY

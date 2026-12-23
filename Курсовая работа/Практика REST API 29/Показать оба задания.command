#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
ROOT="$PWD"
if /usr/sbin/lsof -nP -iTCP:8081 -sTCP:LISTEN >/dev/null 2>&1; then
    echo "Порт 8081 занят. Если включён ручной режим, останови его через Control + C."
    exit 1
fi
DIR=$(mktemp -d)
PID=""
finish() {
  if [[ -n "$PID" ]]; then
    kill "$PID" 2>/dev/null || true
    wait "$PID" 2>/dev/null || true
  fi
  rm -rf "$DIR"
}
trap finish EXIT
trap 'exit 1' INT TERM
echo 'Вариант 29. Сборка учебного REST-сервера на порту 8081…'
clang++ -std=c++17 "$ROOT/rest-c/main.cpp" -lsqlite3 -pthread -o "$DIR/server"
cd "$DIR"
BASE=http://127.0.0.1:8081/api/v1.1
start_server() {
  ./server >server.log 2>&1 &
  PID=$!
  for n in {1..100}; do
    if curl -q --noproxy '*' -fsS --max-time 1 http://127.0.0.1:8081/health >/dev/null 2>&1; then break; fi
    sleep 0.1
  done
  if ! kill -0 "$PID" 2>/dev/null; then cat server.log; exit 1; fi
  head -n 1 server.log
  echo "curl -sS http://127.0.0.1:8081/health"
  call_api 200 http://127.0.0.1:8081/health
  python3 -m json.tool --no-ensure-ascii response.json
  STAMP=$(python3 -c 'import json; print(json.load(open("response.json"))["server_started_at"])')
  grep -Fq "Время запуска сервера: $STAMP" server.log
}
pause_step() {
  if [[ -t 0 && "${AUTO:-0}" != 1 ]]; then
    read -r -p "Нажми Enter для продолжения… " _
  fi
}
call_api() {
  local expected=$1
  shift
  local code
  code=$(curl -q --noproxy '*' -sS --max-time 8 -o response.json -w '%{http_code}' "$@")
  echo "HTTP $code"
  if [[ "$code" != "$expected" ]]; then echo "Ожидался HTTP $expected"; exit 1; fi
}
start_server
echo "BASE=$BASE"
USER_JSON='{"username":"student29","password":"demo29only"}'
echo
echo '1. Регистрация'
echo "curl -i -H 'Content-Type: application/json' -d '$USER_JSON' $BASE/auth/register"
call_api 200 -H "Content-Type: application/json" -d "$USER_JSON" "$BASE/auth/register"
python3 -m json.tool --no-ensure-ascii response.json
pause_step
echo
echo '2. Вход и получение токена'
echo "curl -i -H 'Content-Type: application/json' -d '$USER_JSON' $BASE/auth/login"
call_api 200 -H "Content-Type: application/json" -d "$USER_JSON" "$BASE/auth/login"
TOKEN=$(python3 -c 'import json; print(json.load(open("response.json"))["token"])')
test -n "$TOKEN"
python3 -c 'import json; obj=json.load(open("response.json")); obj["token"]="<получен, скрыт на экране>"; print(json.dumps(obj,ensure_ascii=False))'
pause_step
echo
echo '3. Профиль без токена. Ожидается отказ'
echo "curl -i $BASE/auth/profile"
call_api 401 "$BASE/auth/profile"
cat response.json; echo
echo '4. Профиль с токеном из шага 2'
echo 'curl -i -H "Authorization: Bearer $TOKEN" "$BASE/auth/profile"'
call_api 200 -H "Authorization: Bearer $TOKEN" "$BASE/auth/profile"
python3 -m json.tool --no-ensure-ascii response.json
python3 -c 'import json; p=json.load(open("response.json")); assert p["username"]=="student29" and p["role"]=="user"'
pause_step
echo
echo '5. Проверка поля Output.server_started_at'
calc() {
  echo
  echo "Местное время запроса: $(date '+%Y-%m-%d %H:%M:%S')"
  echo "curl -i -H 'Content-Type: application/json' -H \"Authorization: Bearer \$TOKEN\" -d '$1' \"\$BASE/works/calc-individual\""
  call_api 200 -H "Authorization: Bearer $TOKEN" -H "Content-Type: application/json" -d "$1" "$BASE/works/calc-individual"
  python3 -m json.tool --no-ensure-ascii response.json
  python3 - "$STAMP" <<'PY'
import sys,json
obj=json.load(open("response.json"))
assert obj['server_started_at']==sys.argv[1]
print("Время в ответе совпало с моментом запуска сервера.")
PY
}
calc '[19,5]'
echo 'Повторяем расчёт через две секунды с другим числом.'
sleep 2
calc '[1221]'
echo
echo '6. Проверка истории'
call_api 200 -H "Authorization: Bearer $TOKEN" "$BASE/works/history-individual"
python3 - "$STAMP" <<'PY'
import sys,json
items=json.load(open("response.json"))
assert len(items)==2 and all(i["result"]["server_started_at"]==sys.argv[1] for i in items)
print("Время запуска одинаково в обеих записях истории.")
PY
pause_step
echo
echo '7. Перезапуск только временного сервера на порту 8081'
OLD_STAMP=$STAMP
kill "$PID"
wait "$PID" 2>/dev/null || true
PID=""
start_server
test "$STAMP" != "$OLD_STAMP"
echo "Первый запуск: $OLD_STAMP"
echo "Новый запуск:  $STAMP"
echo 'После перезапуска снова выполняем вход и проверяем расчёт.'
call_api 200 -H "Content-Type: application/json" -d "$USER_JSON" "$BASE/auth/login"
TOKEN=$(python3 -c 'import json; print(json.load(open("response.json"))["token"])')
calc '[19,5]'
echo 'Оба задания выполнены. Временная база будет удалена при выходе.'
pause_step

#!/bin/zsh
set -e
cd "${0:A:h}/rest-c"
if /usr/sbin/lsof -nP -iTCP:8080 -sTCP:LISTEN >/dev/null 2>&1; then
    echo "Останови сервер сочетанием Control + C, затем повтори проверку."
    exit 1
fi
if [[ ! -x ./rest_server || main.cpp -nt ./rest_server ]] || [[ -n "$(find src -type f -newer ./rest_server -print -quit)" ]]; then
    /usr/bin/clang++ -std=c++17 main.cpp -lsqlite3 -pthread -o rest_server
fi
python3 check.py ./rest_server
echo "Проверка завершена. Рабочая история расчётов не изменена."

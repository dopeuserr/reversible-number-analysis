#!/bin/bash
set -eu
cd "$(dirname "$0")/rest-c"
if /usr/sbin/lsof -nP -iTCP:8081 -sTCP:LISTEN >/dev/null 2>&1; then
    echo "Порт 8081 занят. Сначала заверши предыдущую демонстрацию."
    exit 1
fi
clang++ -std=c++17 main.cpp -lsqlite3 -pthread -o rest_server
echo "Открой второе окно Терминала и выполняй команды из файла «Команды curl.txt»."
echo "Чтобы остановить демонстрационный сервер, нажми Control + C."
exec ./rest_server

#!/bin/zsh
set -e
cd "${0:A:h}/rest-c"
url='http://127.0.0.1:8080/'
if /usr/sbin/lsof -nP -iTCP:8080 -sTCP:LISTEN >/dev/null 2>&1; then
    if /usr/bin/curl -fsS --max-time 2 "$url" | /usr/bin/grep -q 'Палиндромы · Вариант 29'; then
        echo "Сервер варианта 29 уже запущен. $url"
        if [[ "${REST29_NO_BROWSER:-}" != 1 ]]; then /usr/bin/open "$url"; fi
        exit 0
    fi
    echo "Порт 8080 уже занят. Закрой предыдущий сервер и повтори запуск."
    exit 1
fi
if [[ ! -x ./rest_server || main.cpp -nt ./rest_server ]] || [[ -n "$(find src -type f -newer ./rest_server -print -quit)" ]]; then
    echo "Сборка сервера C++17…"
    /usr/bin/clang++ -std=c++17 main.cpp -lsqlite3 -pthread -o rest_server
fi
echo "Вариант 29. Для остановки нажми Control + C в этом окне."
if [[ "${REST29_NO_BROWSER:-}" != 1 ]]; then
    (
        for i in {1..70}; do
            if /usr/bin/curl -fsS --max-time 1 "${url}health" >/dev/null 2>&1; then
                /usr/bin/open "$url"
                exit 0
            fi
            sleep 0.1
        done
        echo "Не удалось открыть интерфейс. Адрес сервера $url"
    ) &
fi
exec ./rest_server

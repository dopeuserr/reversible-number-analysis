"""Запуск учебного сервера с временной БД и проверка ответов."""
import http.client, json, pathlib, sys, tempfile, subprocess, time, socket
def request(path, token='', data=None, code=200):
    con = http.client.HTTPConnection('127.0.0.1',8081,timeout=8)
    headers={'Content-Type':'application/json'}
    if token: headers['Authorization']='Bearer '+token
    body=json.dumps(data) if data is not None else None
    con.request('GET' if body is None else 'POST',path,body,headers)
    response=con.getresponse()
    content=response.read()
    con.close()
    assert response.status==code,(response.status,content[:120])
    return json.loads(content)
def run(started_at):
    api='/api/v1.1/'
    def login(user):
        return request(api+'auth/login',data=dict(username=user,password=user))['token']
    u=login('user1')
    admin=login('admin1')
    request(api+'auth/profile',u)
    request(api+'works/calc',u,{'data':[1,2,3]})
    calc=api+'works/calc-individual'
    tests=api+'admin/run-tests-individual'
    history=api+'works/history-individual'
    request(calc,'',[19],401)
    request(tests,u,code=403)
    assert request(api+'admin/run-tests',admin)['passed']==20
    print('Системные тесты: 20/20')
    res=request(tests,admin)
    assert res['total']==res['passed']==20
    print('Тесты варианта 29: 20/20')
    for case in res['cases']: print(case['input'],case['result'])
    for inp in [[12345],[1221],[19,2]]:
        result=request(calc,u,inp)
        out=result["lines"]
        n=inp[0]
        r=int(str(n)[::-1])
        expected=[f'Обратное число: {r}',f'Палиндром: {str(n==r).lower()}',f'Разность: {n-r}']
        if len(inp)==2:
            expected+=['Шаг 1: 110 != 11','Шаг 2: 121 = 121','Найден палиндром: 121 (шаг 2)']
        assert result["server_started_at"] == started_at
        assert out==expected,out
        print(inp,'HTTP 200',*out,sep='\n')
    err=request(calc,u,[19,0],400)
    assert err['error']=='Количество итераций должно быть от 1 до 1000'
    entries=request(history,u)
    assert len(entries)==3 and all(e["result"]["server_started_at"]==started_at for e in entries)
    assert request(history,admin)==[]
    print('HTTP 400, 401, 403 и история проверены')
    for inp in [[19,1],[19,5],[121,3],[57,2],[0,1],[1200,1],[1000000000,1],[196,1000]]:
        result=request(calc,u,inp)
        out=result["lines"]
        x,k=inp
        r=int(str(x)[::-1])
        i=0
        while x!=r and i<k:
            x+=r
            r=int(str(x)[::-1])
            i+=1
            assert out[i+2]==f'Шаг {i}: {x}'+(' = ' if x==r else ' != ')+str(r)
        assert result["server_started_at"]==started_at
        assert len(out)==i+4
        print(inp,'шагов',i,'цифр',len(str(x)))
if __name__=='__main__':
    with socket.socket() as sock:
        sock.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
        sock.bind(('127.0.0.1',8081))
    with tempfile.TemporaryDirectory() as folder:
        pathlib.Path(folder,'data').mkdir()
        def start():
            before = int(time.time())
            srv = subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve())],
                                   cwd=folder, stdout=subprocess.DEVNULL)
            try:
                for _ in range(100):
                    if srv.poll() is not None:
                        raise RuntimeError("Сервер остановлен")
                    try:
                        stamp = request('/health')['server_started_at']
                        fmt = "%Y-%m-%d %H:%M:%S"
                        assert stamp in {time.strftime(fmt, time.localtime(t))
                                         for t in range(before, int(time.time())+1)}
                        return srv, stamp
                    except ConnectionRefusedError:
                        time.sleep(0.1)
                raise RuntimeError("Сервер не ответил")
            except BaseException:
                srv.terminate()
                srv.wait()
                raise
        server, first = start()
        try:
            print("Первый запуск", first)
            time.sleep(2)
            run(first)
            assert request('/health')['server_started_at']==first
        finally:
            server.terminate()
            server.wait()
        server, second = start()
        try:
            print("Повторный запуск", second)
            assert second!=first
            api='/api/v1.1/'
            token=request(api+'auth/login',data=dict(username='user1',password='user1'))['token']
            out=request(api+'works/calc-individual',token,[1221])
            assert out['server_started_at']==second
            items=request(api+'works/history-individual?limit=2',token)
            assert [i['result']['server_started_at'] for i in items]==[second,first]
            print("Время запуска обновилось. Старый результат сохранил прежнее время.")
        finally:
            server.terminate()
            server.wait()

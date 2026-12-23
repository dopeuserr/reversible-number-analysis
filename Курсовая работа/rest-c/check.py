"""Запуск учебного сервера с временной БД и проверка ответов."""
import http.client, json, pathlib, sys, tempfile, subprocess, time, socket
def request(path, token='', data=None, code=200):
    con = http.client.HTTPConnection('127.0.0.1',8080,timeout=8)
    headers={'Content-Type':'application/json'}
    if token: headers['Authorization']='Bearer '+token
    body=json.dumps(data) if data is not None else None
    con.request('GET' if body is None else 'POST',path,body,headers)
    response=con.getresponse()
    content=response.read()
    con.close()
    assert response.status==code,(response.status,content[:120])
    return json.loads(content)
def run():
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
        out=request(calc,u,inp)
        n=inp[0]
        r=int(str(n)[::-1])
        expected=[f'Обратное число: {r}',f'Палиндром: {str(n==r).lower()}',f'Разность: {n-r}']
        if len(inp)==2:
            expected+=['Шаг 1: 110 != 11','Шаг 2: 121 = 121','Найден палиндром: 121 (шаг 2)']
        assert out==expected,out
        print(inp,'HTTP 200',*out,sep='\n')
    err=request(calc,u,[19,0],400)
    assert err['error']=='Количество итераций должно быть от 1 до 1000'
    assert len(request(history,u))==3
    assert request(history,admin)==[]
    print('HTTP 400, 401, 403 и история проверены')
    for inp in [[57,2],[0,1],[1200,1],[1000000000,1],[196,1000]]:
        out=request(calc,u,inp)
        x,k=inp
        r=int(str(x)[::-1])
        i=0
        while x!=r and i<k:
            x+=r
            r=int(str(x)[::-1])
            i+=1
            assert out[i+2]==f'Шаг {i}: {x}'+(' = ' if x==r else ' != ')+str(r)
        assert len(out)==i+4
        print(inp,'шагов',i,'цифр',len(str(x)))
if __name__=='__main__':
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',8080))
    with tempfile.TemporaryDirectory() as folder:
        pathlib.Path(folder,'data').mkdir()
        server=subprocess.Popen([str(pathlib.Path(sys.argv[1]).resolve())],cwd=folder,stdout=subprocess.DEVNULL)
        try:
            for _ in range(100):
                if server.poll() is not None: raise RuntimeError('Сервер остановлен')
                try:
                    request('/health')
                    break
                except ConnectionRefusedError: time.sleep(0.1)
            run()
        finally:
            server.terminate()
            server.wait()

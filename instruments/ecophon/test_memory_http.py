"""Actual local HTTP/native memory control versus explicit-control oracle."""
import base64
import json
import http.client
import select
import socket
import sys
import threading
import urllib.error
import urllib.request
from live import make_server

A = (240, 210, 15)
B = (35, 40, 175)
C = (120, 99, 70)

with make_server(sys.argv[1], 0) as server:
    worker = threading.Thread(target=server.serve_forever, daemon=True)
    worker.start()
    base = 'http://127.0.0.1:' + str(server.server_address[1])

    def post(path, body, status=200, authorized=True):
        headers = {'Content-Type': 'application/json'}
        if authorized:
            headers['X-Ecophon-Fixture'] = '1'
        req = urllib.request.Request(base + path, json.dumps(body).encode(), headers)
        try:
            response = urllib.request.urlopen(req, timeout=5)
        except urllib.error.HTTPError as exc:
            response = exc
        with response:
            assert response.code == status, (path, response.code, status)
            return json.load(response)

    def reset(preset):
        return post('/reset', {'seed': 42, 'preset': preset})['generation']

    def step(gen, controls, frozen=0):
        f, s, p = controls
        return post('/step', dict(generation=gen, fertility=f, sharing=s, pressure=p, frozen=frozen))

    def memory(gen, action, slot=None, status=200):
        body = dict(generation=gen)
        if slot is not None:
            body['slot'] = slot
        return post('/memory/' + action, body, status)

    def comparable(result):
        result = dict(result)
        del result['generation']
        assert len(base64.b64decode(result['pcm'], validate=True)) == 4800
        assert result['state_source'] == 'local native core (not device telemetry)'
        return result

    def mix(a, b, n):
        return tuple((x * (40-n) + y * n) // 40 for x,y in zip(a,b))

    try:
        comparisons = sounding = 0
        g = reset(0)
        memory(g, 'recall', 0, 409)  # initially empty
        assert post('/reset', {'seed':42,'preset':0})['memory_slots']==[None,None]
        for preset in range(3):
            for takeover in (False, True):
                g = reset(preset)
                actual = [step(g,A)]
                assert memory(g,'capture',0)['controls']==list(A)
                actual.append(step(g,B))
                assert memory(g,'capture',1)['controls']==list(B)
                assert memory(g,'recall',0)['controls']==list(A)
                expected = [A,B]
                for n in range(1,46):
                    if n == 8:
                        assert memory(g,'capture',0)['controls']==list(mix(B,A,7))  # detached target must not change
                        memory(g-1,'recall',1,409)
                        memory(g,'capture',2,400)
                        post('/memory/step',dict(generation=g,slot=0),400)
                        post('/memory/step',dict(generation=g),403,False)
                    if takeover and n == 15:
                        actual.append(step(g,C))
                    else:
                        actual.append(memory(g,'step'))
                    expected.append(C if takeover and n>=15 else mix(B,A,min(n,40)))
                memory(g,'recall',1)
                actual.append(step(g,C,1))  # freeze and manual control cancel recall
                expected.append(C)
                memory(g,'recall',1,409)
                actual.append(memory(g,'step'))
                expected.append(C)
                post('/panic',dict(generation=g))
                for action,slot in [('capture',0),('recall',0),('step',None)]:
                    memory(g,action,slot,409)
                reset_receipt=post('/reset', {'seed':42,'preset':preset})
                assert reset_receipt['memory_slots']==[list(mix(B,A,7)),list(B)]
                h=reset_receipt['generation']
                for i,(got,controls) in enumerate(zip(actual,expected)):
                    want = step(h,controls,int(i>=len(expected)-2))
                    assert comparable(got)==comparable(want),(preset,takeover,i)
                    comparisons+=1
                    sounding+=any(base64.b64decode(got['pcm']))
                # Retained B is still available in the new generation; old generation is not.
                memory(g,'recall',1,409)
                step(h,A)
                memory(h,'recall',1)
                assert memory(h,'step')['controls']==list(mix(A,B,1))
        assert comparisons==294 and sounding>0
        # On Windows a server closing with unread request bytes can reset the
        # connection before the client receives its 403. Exercise split TCP
        # delivery against the real native fixture, not a mocked handler.
        def raw(path, headers, body=b'', split=False, eof=False):
            port = server.server_address[1]
            with socket.create_connection(('127.0.0.1', port), timeout=5) as sock:
                request = ('POST '+path+' HTTP/1.0\r\nHost: 127.0.0.1:'+str(port)+
                           '\r\nContent-Type: application/json\r\n'+headers+'\r\n').encode('ascii')
                sock.sendall(request)
                if split:
                    assert not select.select([sock], [], [], 0.10)[0], 'premature response before framed body'
                if body:
                    sock.sendall(body)
                if eof:
                    sock.shutdown(socket.SHUT_WR)
                response = http.client.HTTPResponse(sock)
                response.begin()
                with response:
                    return response.status, json.loads(response.read())

        split_count = 0
        for preset in range(3):
            g = reset(preset)
            step(g, A)
            memory(g, 'capture', 0)
            step(g, B)
            memory(g, 'recall', 0)
            body = json.dumps(dict(generation=g)).encode()
            length = 'Content-Length: '+str(len(body))+'\r\n'
            for path in ('/memory/step', '/panic'):
                for _ in range(2):
                    assert raw(path,length,body,split=True)==(403,{'error':'local fixture only'})
                    split_count += 1
            # Malformed/ambiguous framing cannot dispatch even with a valid token.
            token = 'X-Ecophon-Fixture: 1\r\n'
            for framing in ('Content-Length: 10\r\nContent-Length: 10\r\n',
                            'Transfer-Encoding: chunked\r\nContent-Length: 10\r\n',
                            'Content-Length: 513\r\n', 'Content-Length: -1\r\n'):
                assert raw('/panic',token+framing)[0]==400
                assert raw('/panic',framing)[0]==403
            assert raw('/panic',token+length,body[:-1],eof=True)[0]==400
            assert raw('/panic',length,body[:-1],eof=True)[0]==403
            got = memory(g, 'step')
            h = reset(preset)
            step(h, A)
            step(h, B)
            want = step(h, mix(B,A,1))
            assert comparable(got)==comparable(want), ('framing changed native state',preset)
        assert split_count==12
        print(f'PASS HTTP framing: {split_count} split 403s, 30 malformed/truncated refusals, 3 exact native no-advance oracles')
        print(f'PASS HTTP/native memory: {comparisons} exact PCM/state blocks, {sounding} sounding; detached recall, manual/freeze, stale/panic and retained slot')
    finally:
        server.shutdown()
        worker.join()

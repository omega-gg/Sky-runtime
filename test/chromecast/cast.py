"""Chromecast probe, a second sender next to Sky (see Sky/doc/chromecast.md).

  python cast.py <address> status          the applications running on the device
  python cast.py <address> media           the media status of the receiver, with videoInfo
  python cast.py <address> stop            stops its media session, as another sender would
  python cast.py <address> launch <appId>  launches an application (233637DE: YouTube)
"""

import json, socket, ssl, struct, sys

RECEIVER   = 'urn:x-cast:com.google.cast.receiver'
CONNECTION = 'urn:x-cast:com.google.cast.tp.connection'
MEDIA      = 'urn:x-cast:com.google.cast.media'


def varint(n):
    out = b''
    while n >= 0x80:
        out += bytes([(n & 0x7f) | 0x80])
        n >>= 7
    return out + bytes([n])


def field(number, data):
    return varint(number << 3 | 2) + varint(len(data)) + data


# NOTE: A CastMessage: protocol, source, destination, namespace, payload type, payload.
def message(namespace, payload, destination=b'receiver-0'):
    body = (b'\x08\x00' + field(2, b'sender-0') + field(3, destination)
            + field(4, namespace.encode()) + b'\x28\x00'
            + field(6, json.dumps(payload).encode()))
    return struct.pack('>I', len(body)) + body


def payload(data):
    i = 0
    while i < len(data):
        key = data[i]; i += 1
        if key & 7 == 0:
            while data[i] & 0x80: i += 1
            i += 1
            continue
        n = s = 0
        while True:
            b = data[i]; i += 1
            n |= (b & 0x7f) << s; s += 7
            if b < 0x80: break
        if key >> 3 == 6: return data[i:i + n].decode()
        i += n


def read(sock, kind):
    while True:
        size = struct.unpack('>I', sock.recv(4))[0]
        data = b''
        while len(data) < size: data += sock.recv(size - len(data))
        text = payload(data)
        if text and kind in text: return json.loads(text)


def connect(address):
    context = ssl.create_default_context()
    context.check_hostname = False
    context.verify_mode = ssl.CERT_NONE
    sock = context.wrap_socket(socket.create_connection((address, 8009), 20))
    sock.sendall(message(CONNECTION, {'type': 'CONNECT'}))
    return sock


def transport(sock):
    sock.sendall(message(RECEIVER, {'type': 'GET_STATUS', 'requestId': 1}))
    applications = read(sock, 'RECEIVER_STATUS')['status'].get('applications', [])
    if not applications: sys.exit('no application')
    id = applications[0]['transportId'].encode()
    sock.sendall(message(CONNECTION, {'type': 'CONNECT'}, id))
    sock.sendall(message(MEDIA, {'type': 'GET_STATUS', 'requestId': 2}, id))
    return id, read(sock, 'MEDIA_STATUS')['status']


def main():
    if len(sys.argv) < 3: sys.exit(__doc__)
    sock = connect(sys.argv[1])
    command = sys.argv[2]
    if command == 'status':
        sock.sendall(message(RECEIVER, {'type': 'GET_STATUS', 'requestId': 1}))
        applications = read(sock, 'RECEIVER_STATUS')['status'].get('applications', [])
        print([(a['displayName'], a.get('isIdleScreen')) for a in applications] or 'none')
    elif command == 'media':
        for status in transport(sock)[1]:
            print(status.get('playerState'), round(status.get('currentTime', 0), 1),
                  status.get('videoInfo'), status.get('volume'))
    elif command == 'stop':
        id, status = transport(sock)
        if not status: sys.exit('no media session')
        session = status[0]['mediaSessionId']
        sock.sendall(message(MEDIA, {'type': 'STOP', 'mediaSessionId': session,
                                     'requestId': 3}, id))
        print('stopped', session, read(sock, 'MEDIA_STATUS')['status'])
    elif command == 'launch' and len(sys.argv) > 3:
        sock.sendall(message(RECEIVER, {'type': 'LAUNCH', 'appId': sys.argv[3],
                                        'requestId': 1}))
        print('launched', sys.argv[3])
    else:
        sys.exit('unknown command ' + command)


main()

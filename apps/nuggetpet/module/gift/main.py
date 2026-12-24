# The gift's own Wi-Fi network and page. Runs on the Wi-Fi module (MicroPython, ESP32-C6).
# Talks to the main processor over the console, one line at a time:
#   out: @B phones up free   every second       @N hex       a note
#        @A on hour minute   set the alarm      @W ok|bad    answer to a new password
#        @P what value       one press: 1 pet, 2 a button, 3 game, 4 the ringing alarm, 6 the lights
#        @G mask             game buttons held, repeated while any is
#        @M 1|0              radio on or off, pressed on the phone
#        @R ok|off|new       answer to @R; new: another station from here on
#        @J state number name song   the radio; the texts in hex, - for none. Also every 3 seconds
#        @T yymmddhhmmssw     the time here; w: 1 Monday to 7 Sunday
#        @O tenths sky           the weather outside: degrees C, what the sky does. Every minute
#   in:  @S full fun rest love flags screen on hour minute unread light
#        @R 1|0|2|3|4 radio on, off, next, previous, random     @C total: how much music it has room for
#        @K saved   @F no room   @X not done   @W hex: a password   @Q: back to the console
import machine, micropython, sys, time


@micropython.viper
def _clock(v: int):
    p = ptr32(0x60002014)
    i = 0
    while i < 3000:
        i += 1
    p[0] = v
    i = 0
    while i < 3000:
        i += 1


# This module misreads its program memory now and then at 80 MHz while the radio is on,
# and crashes. At 20 MHz it does not. Must happen before the radio starts.
machine.freq(80000000)
_clock(-0x80000000)                     # the same speed once, so the function itself is loaded
_irq = machine.disable_irq()
_clock(0x30103)
machine.enable_irq(_irq)

import binascii, errno, gc, hashlib, json, network, os, select, socket

NAME = 'Nugget'
state = {'ok': False, 'radio': 0, 'home': '', 'homes': [], 'net': '', 'station': 0, 'song': '', 'place': '', 'sky': 0, 'temp': 0}
heard_at = None
answer = None
phones = []                             # open remote controls: [socket, bytes so far, last heard]
ap = network.WLAN(network.AP_IF)


def password():
    try:
        with open('/password') as f:
            return f.read()
    except OSError:
        return ''


def good(p, spaces=False):
    return 8 <= len(p) <= 63 and all(31 + (not spaces) < ord(c) < 127 for c in p)


def network_on():
    ap.active(False)
    p = password()
    if not good(p):
        return False                    # never an open network
    ap.active(True)
    ap.config(essid=NAME, password=p, authmode=network.AUTH_WPA2_PSK, max_clients=3)
    ap.config(txpower=8)
    return True


# ---- lines to the main processor ----
link = None                             # the fast link, while the radio is on


def say(*a):
    if link:
        link.write(' '.join(str(x) for x in a) + '\n')
    else:
        print(*a)


# ---- lines from the main processor ----
keys = select.poll()
keys.register(sys.stdin, select.POLLIN)
line = ''


def words():
    global line, heard_at, answer, allowed
    while link.any() if link else keys.poll(0):
        c = link.read(1) if link else sys.stdin.buffer.read(1)      # bytes: the start-up knocking is not text
        if c not in b'\r\n':
            line = line + chr(c[0]) if len(line) < 200 else ''
            continue
        w, line = line.split(), ''
        if not w:
            continue
        try:
            if w[0] == '@S' and len(w) == 12:
                n = [int(x) for x in w[1:]]
                state.update(zip(('full', 'fun', 'rest', 'love', 'flags', 'screen', 'on', 'hour', 'minute', 'unread', 'light'), n))
                heard_at = time.ticks_ms()
                state['ok'] = True
                tell()
            elif w[0] == '@C':
                allowed = int(w[1])
                heard_at = time.ticks_ms()
            elif w[0] == '@R':
                if w[1] in '23':
                    choose(state['station'] + (1 if w[1] == '2' else -1))
                elif w[1] == '4':
                    surprise()
                elif w[1] == '1':
                    radio_on()
                else:
                    radio_off(0)
            elif w[0] in ('@K', '@F', '@X'):
                answer = w[0][1]
            elif w[0] == '@W':
                p = binascii.unhexlify(w[1]).decode()
                if good(p):
                    with open('/password', 'w') as f:
                        f.write(p)
                    say('@W ok')
                    network_on()
                else:
                    say('@W bad')
            elif w[0] == '@Q':
                raise KeyboardInterrupt
        except (ValueError, IndexError, UnicodeError):
            pass


def beat():
    global beat_at
    if time.ticks_diff(time.ticks_ms(), beat_at) >= 1000:
        beat_at = time.ticks_ms()
        up = ap.active()
        say('@B', len(ap.status('stations')) if up else 0, 1 if up else 0, gc.mem_free())


beat_at = time.ticks_ms()


def ask(text, wait=2500):               # sends a line, waits for @K, @F or @X
    global answer
    answer = None
    say(text)
    t = time.ticks_ms()
    while answer is None and time.ticks_diff(time.ticks_ms(), t) < wait:
        words()
        time.sleep_ms(5)
    return answer or 'T'


# ---- the page ----
def reply(c, body, kind='application/json', code='200 OK'):
    if isinstance(body, str):
        body = body.encode()
    c.write(b'HTTP/1.1 %s\r\nContent-Type: %s; charset=utf-8\r\nContent-Length: %d\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n'
            % (code.encode(), kind.encode(), len(body)))
    c.write(body)


def page(c):
    size = os.stat('/page.html')[6]
    c.write(b'HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\nContent-Length: %d\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n' % size)
    with open('/page.html', 'rb') as f:
        while True:
            b = f.read(1024)
            if not b:
                break
            c.write(b)


def serve(c):
    c.settimeout(2)
    data = b''
    while b'\r\n\r\n' not in data and len(data) < 4096:
        b = c.recv(1024)
        if not b:
            return
        data += b
    head, _, body = data.partition(b'\r\n\r\n')
    first = head.split(b'\r\n', 1)[0].split(b' ')
    if len(first) < 2:
        return
    path = first[1].split(b'?')[0]
    if first[0] == b'POST':
        size = 0
        for h in head.split(b'\r\n')[1:]:
            k, _, v = h.partition(b':')
            if k.strip().lower() == b'content-length':
                size = int(v)
        if size > 400:
            return reply(c, '{"r":"X"}', code='413 Too Large')
        while len(body) < size:
            b = c.recv(size - len(body))
            if not b:
                return
            body += b
        if path == b'/api/note' and 0 < size <= 360:
            body.decode()               # must be proper text
            return reply(c, json.dumps({'r': ask('@N ' + binascii.hexlify(body).decode())}))
        if path == b'/api/wifi':
            name, _, p = body.decode().partition('\n')
            if state['radio'] > 0 or not 0 < len(name.encode()) <= 32 or (p and not good(p, True)):
                return reply(c, '{"r":"X"}')
            if not p:                   # one it knows: the password stays
                p = dict(homes()).get(name, '')
            keep([(name, p)] + [n for n in homes() if n[0] != name])
            tell()
            return reply(c, '{"r":"K"}')
        if path == b'/api/forget':
            name = body.decode()
            if state['radio'] > 0 or name not in state['homes']:
                return reply(c, '{"r":"X"}')
            keep([n for n in homes() if n[0] != name])
            tell()
            return reply(c, '{"r":"K"}')
        if path == b'/api/place':
            name = ' '.join(body.decode().split())
            if len(name.encode()) > 60 or any(ord(c) < 32 for c in name):
                return reply(c, '{"r":"X"}')
            place_is(name)
            tell()
            return reply(c, '{"r":"K"}')
        if path == b'/api/alarm':
            on, hour, minute = [int(x) for x in body.split()]
            if on in (0, 1) and 0 <= hour < 24 and 0 <= minute < 60:
                return reply(c, json.dumps({'r': ask('@A %d %d %d' % (on, hour, minute))}))
        return reply(c, '{"r":"X"}', code='400 Bad Request')
    if path == b'/api/wifi':
        return reply(c, json.dumps({'r': around()}))
    if path == b'/api/stations':
        return reply(c, json.dumps([x[0] for x in STATIONS]))
    if path == b'/api/state':
        return reply(c, json.dumps(state))
    if path == b'/ws':
        for h in head.split(b'\r\n')[1:]:
            k, _, v = h.partition(b':')
            if k.strip().lower() == b'sec-websocket-key':
                ws_open(c, v.strip())
                return True
    if path == b'/':
        return page(c)
    reply(c, '', 'text/plain', '404 Not Found')


# ---- the remote control: a WebSocket, so presses arrive at once ----
def ws_open(c, key):
    a = binascii.b2a_base64(hashlib.sha1(key + b'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest()).strip()
    c.write(b'HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ' + a + b'\r\n\r\n')
    c.setblocking(False)
    while len(phones) > 2:
        hang_up(phones[0])
    phones.append([c, b'', time.ticks_ms()])
    wait.register(c, select.POLLIN)
    tell()


def hang_up(p):
    if p in phones:
        phones.remove(p)
        wait.unregister(p[0])
        p[0].close()


def tell():                             # the state, to every open remote control
    if not phones:
        return
    b = json.dumps(state).encode()
    b = (bytes((0x81, len(b))) if len(b) < 126 else bytes((0x81, 126, len(b) >> 8, len(b) & 255))) + b
    for p in list(phones):
        try:
            p[0].write(b)
        except OSError:
            hang_up(p)


def pressed(m):                         # c<time and zone>, p0-p3 pet, k0-k4 a button, g0/g1 game, r0/r1 ringing, l0-l4 lights, h<mask> held, i idle
    k, v = m[:1], m[1:]
    if k == 'm' and v in ('0', '1'):
        say('@M', v)
    elif k == 'c':
        time_from_phone([int(x) for x in v.split(',')])
    elif m == 'sr':
        surprise()
        if state['radio'] <= 0:
            say('@M 1')
    elif k == 's' and v.isdigit():
        choose(int(v))
    elif k in ('p', 'k', 'g', 'r', 'l') and v in ('0', '1', '2', '3', '4'):
        say('@P', 'pkgr-l'.find(k) + 1, v)
    elif k == 'h' and 0 <= int(v) < 256:
        say('@G', int(v))


def listen(p):
    b = p[0].recv(512)
    if not b:
        return hang_up(p)
    p[2] = time.ticks_ms()
    b = p[1] + b
    while len(b) >= 6:
        n = b[1] & 127
        if not b[1] & 128 or n > 60 or b[0] & 15 == 8:
            return hang_up(p)           # nothing we send, or goodbye
        if len(b) < n + 6:
            break
        if b[0] & 15 == 1 and n:
            try:
                pressed(bytes(b[6 + i] ^ b[2 + (i & 3)] for i in range(n)).decode())
            except (ValueError, UnicodeError):
                pass
        b = b[n + 6:]
    p[1] = b


# ---- the time ----
# The clock chip forgets it when the gift is switched off. A phone that opens the page tells it,
# with the hours that count here; knowing those, the internet can tell it too.
EPOCH = 0 if time.gmtime(0)[0] == 1970 else 946684800
LOST = 16                               # in the state's flags: the clock is not set
ahead = None                            # what to add to this module's own clock; None: it has not been told
zone = []                               # minutes east of Greenwich, then from when (UTC) other minutes, twice at most
asked = None                            # the open question to a time server
asked_at = told = told_time_at = 0
code = b''
seek = None                             # networks to try, only to ask for the time; None: not at it
seek_at = 0
look_at = time.ticks_add(time.ticks_ms(), 20000)
looks = 0


def zone_ok(z):
    return len(z) in (1, 3, 5) and all(-840 <= m <= 840 for m in z[::2])


def time_is(utc):
    global ahead, told
    ahead, told = utc - int(time.time()), 0


def time_from_phone(n):                 # UTC in seconds since 1970, then the zone
    global zone
    if not 1767225600 < n[0] < 4102444800 or not zone_ok(n[1:]):
        return
    if n[1:] != zone:
        zone = n[1:]
        with open('/zone', 'w') as f:
            json.dump(zone, f)
    time_is(n[0])


def tell_time():
    global told, told_time_at
    t = int(time.time()) + ahead
    m = zone[0]
    for i in range(1, len(zone), 2):
        if t >= zone[i]:
            m = zone[i + 1]
    y, mo, d, h, mi, s, w = time.gmtime(t + m * 60 - EPOCH)[:7]
    told, told_time_at = told + 1, time.ticks_ms()
    say('@T', '%02d%02d%02d%02d%02d%02d%d' % (y % 100, mo, d, h, mi, s, w + 1))


def time_ask():
    global asked, asked_at, code
    asked_at = time.ticks_ms()
    s = None
    try:
        dog.feed()
        a = socket.getaddrinfo('pool.ntp.org', 123, 0, socket.SOCK_DGRAM)[0][-1]
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.setblocking(False)
        code = os.urandom(8)            # comes back in the answer
        s.sendto(b'\x23' + bytes(39) + code, a)
        asked = s
    except OSError:
        if s:
            s.close()
    dog.feed()


def time_heard():
    global asked
    try:
        b = asked.recv(48)
    except OSError:
        b = None
    if b and len(b) == 48 and b[0] & 7 == 4 and b[0] >> 6 != 3 and 0 < b[1] < 16 and b[24:32] == code:
        t = int.from_bytes(b[40:44], 'big') - 2208988800
        time_is(t if t > 0 else t + (1 << 32))
    elif time.ticks_diff(time.ticks_ms(), asked_at) < 3000:
        return
    asked.close()
    asked = None


# ---- the weather ----
# From open-meteo.com, free for private use and without an account. It is asked only once somebody has
# typed a city on the page, and gets that city's name, later its position to about a kilometre.
CLEAR, NIGHT, CLOUDS, FOG, RAIN, SNOW, STORM = 1, 2, 3, 4, 5, 6, 7      # state['sky']; 0 not yet, -1 no such city
place = None                            # [the name, latitude, longitude]; without the last two until it is found
sky_at = None                           # when it was last heard
sky_told = 0
web = None                              # the connection
web_got = b''
web_at = 0


def place_is(name):
    global place, sky_at, look_at
    place, sky_at = [name] if name else None, None
    state['place'], state['sky'] = name, 0
    place_keep()
    web_stop()
    look_at = time.ticks_ms()


def place_keep():
    with open('/place', 'w') as f:
        json.dump(place, f)


def place_load():
    global place
    try:
        with open('/place') as f:
            p = json.load(f)
        if p and len(p) in (1, 3) and isinstance(p[0], str):
            place, state['place'] = p, p[0]
    except (OSError, ValueError, TypeError):
        pass


def web_ask():
    global web, web_got, web_at
    web_got, web_at = b'', time.ticks_ms()
    if len(place) == 1:
        host = 'geocoding-api.open-meteo.com'
        name = place[0].split(',')[0].strip()
        if name.lower() in ('sài gòn', 'sai gon', 'saigon', 'sg', 'hcm', 'tphcm'):
            name = 'Ho Chi Minh'
        path = '/v1/search?count=10&language=vi&name=' + ''.join('%%%02X' % c for c in name.encode())
    else:
        host = 'api.open-meteo.com'
        path = '/v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,is_day' % (place[1], place[2])
    try:
        dog.feed()
        a = socket.getaddrinfo(host, 80, 0, socket.SOCK_STREAM)[0][-1]
        dog.feed()
        web = socket.socket()
        web.settimeout(3)
        web.connect(a)
        web.write(b'GET %s HTTP/1.0\r\nHost: %s\r\n\r\n' % (path.encode(), host.encode()))
        web.setblocking(False)
    except OSError:
        web_stop()
    dog.feed()


def web_stop():
    global web, web_got
    if web:
        web.close()
    web, web_got = None, b''


def web_heard():
    global web_got
    try:
        b = web.recv(1024)
        if b:
            web_got += b
            if len(web_got) > 24000:
                web_stop()
            return
        head, _, body = web_got.partition(b'\r\n\r\n')
        web_stop()
        if b' 200' in head.split(b'\r\n')[0]:
            understand(json.loads(body))
    except OSError as e:
        if e.errno != errno.EAGAIN or time.ticks_diff(time.ticks_ms(), web_at) > 8000:
            web_stop()
    except (ValueError, KeyError, TypeError, AttributeError):
        web_stop()


def understand(a):
    global place, sky_at, looks, web_at
    if len(place) == 1:
        found = [r for r in a.get('results') or [] if 'latitude' in r]
        if found:                       # the biggest of that name, in the country or region after a comma
            more = place[0].partition(',')[2].strip().lower()
            r = max(found, key=lambda r: (bool(more) and more in ' '.join(str(r.get(k)) for k in ('admin1', 'country', 'country_code')).lower(),
                                          r.get('population') or 0))
            place = [r['name'] + (', ' + r['country'].split(' (')[0] if r.get('country') else ''), float(r['latitude']), float(r['longitude'])]
            state['place'] = place[0]
            place_keep()
            web_at = None               # and now its weather
        else:
            state['sky'] = -1
        return tell()
    n = a['current']
    c = n['weather_code']
    state['temp'] = round(n['temperature_2m'] * 10)
    state['sky'] = (CLEAR if n['is_day'] else NIGHT) if c < 2 else CLOUDS if c < 4 else FOG if c < 50 else \
        SNOW if 70 < c < 78 or 84 < c < 87 else STORM if c > 94 else RAIN
    sky_at, looks = time.ticks_ms(), 0
    tell_sky()
    tell()


def tell_sky():
    global sky_told
    sky_told = time.ticks_ms()
    say('@O', state['temp'], state['sky'])


def sky_due():
    return place and state['sky'] >= 0 and (sky_at is None or time.ticks_diff(time.ticks_ms(), sky_at) > 3600000)


# ---- a short visit to a saved network, for the time and the weather ----
def seek_next():
    global seek_at, asked_at, web_at
    seek_at, asked_at, web_at = time.ticks_ms(), None, None
    if not seek:
        return seek_stop()
    name, p = seek.pop(0)
    try:
        home.disconnect()
    except OSError:
        pass
    try:
        home.connect(name, p) if p else home.connect(name)
    except OSError:
        pass


def seek_stop():
    global seek
    if seek is not None:
        seek = None
        web_stop()
        try:
            home.disconnect()
        except OSError:
            pass
        home.active(False)


def clock():
    global seek, look_at, looks, sky_at
    now = time.ticks_ms()
    lost = state['ok'] and state['flags'] & LOST
    if asked:
        time_heard()
    if web:
        web_heard()
    if ahead is not None and zone and (not told or time.ticks_diff(now, told_time_at) > (3000 if lost or told < 3 else 600000)):
        tell_time()
    if sky_at is not None and state['sky'] > 0:
        if time.ticks_diff(now, sky_at) > 10800000:
            state['sky'], sky_at = 0, None                  # too old to be true
            tell()
        elif time.ticks_diff(now, sky_told) > 60000:
            tell_sky()
    no_time = lost and ahead is None and zone
    if seek is not None:
        if not no_time and not web and not sky_due():
            seek_stop()
        elif home.isconnected():
            if no_time and asked_at is None:
                time_ask()
            if sky_due() and not web and web_at is None:
                web_ask()
        if seek is not None and time.ticks_diff(now, seek_at) > 15000 and not web:
            seek_next()
    elif link:
        if state['radio'] == PLAYING and sky_due() and not web and (web_at is None or time.ticks_diff(now, web_at) > 60000):
            web_ask()
    elif (no_time or sky_due()) and time.ticks_diff(now, look_at) > 0 and not ap.status('stations'):
        looks += 1                      # not while a phone is here: joining a network can throw it out
        home.active(True)
        here = near()
        seek = [n for n in homes() if n[0].encode() in here]
        look_at = time.ticks_add(time.ticks_ms(), 600000 if looks < 6 else 3600000)
        seek_next()


# ---- the radio ----
# The gift joins the home network only while it plays. The console is too slow for music, so
# a second serial port takes over its two pins, at 460800, and gives them back afterwards.
# Plain MP3 over plain HTTP, without a detour to another address; up to 128 kbps is sure to work.
STATIONS = (
    ('Radio Paradise', 'stream.radioparadise.com', 80, '/mp3-128'),
    ('Crooner Radio Love', 'croonerradio_love.ice.infomaniak.ch', 80, '/croonerradio-love-midfi.mp3'),
    ('Lofi 24/7', 'usa9.fastcast4u.com', 80, '/proxy/jamz?mp=/1'),
    ('Chilltrax', 'server1.chilltrax.com', 9000, '/'),
    ('Cherry Radio • Nhạc trữ tình', 'a11.asurahosting.com', 6750, '/radio.mp3'),
    ('Hà Nội Community Radio', 'ha-noi-community-radio.radiocult.fm', 80, '/stream'),
    ('Pop Hits', '24293.live.streamtheworld.com', 80, '/977_MIX_SC'),
    ('Love Songs', 'mediagw.e-tiger.net', 80, '/stream/zc28'),
    ('Acoustic', 'mediagw.e-tiger.net', 80, '/stream/zc12'),
    ('K-Pop', '0n-kpop.radionetz.de', 80, '/0n-kpop.mp3'),
    ('Tokyo Groove', 'stm.sistemayuki.com', 1155, '/stream'),
    ('Anime', 'yggdrasil.l-w.ca', 8000, '/live'),
    ('Disney', 'air.radioart.com', 80, '/fDisney.mp3'),
    ('Bossa Nova', 'live.radioart.com', 80, '/fSmooth_bossa_nova.mp3'),
    ('Romantic Piano', 'drive.uber.radio', 80, '/uber/lrromanticpiano/icecast.audio'),
    ('Smooth Jazz', '17563.live.streamtheworld.com', 80, '/977_SMOOJAZZ_SC'),
    ('Piano Jazz', 'jzr-piano.ice.infomaniak.ch', 80, '/jzr-piano.mp3'),
    ('Soul', 'jazz-wr10.ice.infomaniak.ch', 80, '/jazz-wr10-128.mp3'),
    ('Nhạc Pháp', 'jazz-wr18.ice.infomaniak.ch', 80, '/jazz-wr18-128.mp3'),
    ('80s Hits', 'c2.auracast.net', 8048, '/stream'),
    ('Country', '15113.live.streamtheworld.com', 80, '/977_COUNTRY_SC'),
    ('Japan Hits', 'quincy.torontocast.com', 2020, '/stream.mp3'),
    ('Movie Music', 'quincy.torontocast.com', 2410, '/stream'),
    ('Game Music', 'radio.vgmradio.com', 8040, '/stream'),
    ('Classical', 'media-ice.musicradio.com', 80, '/ClassicFMMP3'),
    ('Salsa', 'latinasalsa.ice.infomaniak.ch', 80, '/latinasalsa.mp3'),
    ('Reggae', 'antares.dribbcast.com', 4346, '/stream'),
    ('Piano for Sleep', 'air.radioart.com', 80, '/fPiano_for_sleep.mp3'),
    ('Lullaby', 'air.radioart.com', 80, '/fLullaby.mp3'),
    ('Christmas', '0n-christmas.radionetz.de', 80, '/0n-christmas.mp3'),
)
OFF, JOINING, CALLING, PLAYING, NO_WIFI, NO_STATION, NO_HOME = 0, 1, 2, 3, -1, -2, -3   # state['radio']
PINS = (0x60090044, 0x60090048, 0x60091594, 0x60091598)     # what pins 16 and 17 do
home = network.WLAN(network.STA_IF)
bag = []                                # stations the random button has left
nets = []                               # what to join, in order
net = net_at = 0                        # which one now, and since when
pins = None
allowed = sent = 0
air = None                              # the connection to the station
air_head = b''
news_every = news_left = 0               # the song's name comes between the music, every so many bytes
news = None                             # what has come of it
news_size = 0
told_at = 0
air_at = 0                              # when it last did something
tries = 0
room = bytearray(1024 + 5)
music = memoryview(room)


def radio(n):
    if state['radio'] != n:
        state['radio'] = n
        if n <= 0:
            state['song'] = ''
        now_on()
        tell()


def now_on():
    global told_at
    told_at = time.ticks_ms()
    say('@J', state['radio'], state['station'], binascii.hexlify(STATIONS[state['station']][0].encode()).decode(),
        binascii.hexlify(state['song'].encode()).decode() or '-')


def choose(n):                          # another station, playing or not
    global tries, air_at
    n %= len(STATIONS)
    if n == state['station']:
        return
    state['station'], state['song'] = n, ''
    with open('/station', 'w') as f:
        f.write(str(n))
    if link:
        hang_up_air()
        say('@R new')
        tries, air_at = 0, time.ticks_ms()
        if state['radio'] == PLAYING:
            state['radio'] = CALLING
    elif state['radio'] < 0:
        state['radio'] = OFF
    now_on()
    tell()


def surprise():                         # any station; none comes twice before all have been
    global bag
    if not bag:
        bag = [n for n in range(len(STATIONS)) if n != state['station']]
    n = bag.pop(os.urandom(1)[0] % len(bag))
    if n == state['station']:
        return surprise()
    choose(n)


def song(b):                            # StreamTitle='Somebody - Something';...
    b = b.rstrip(b'\0')
    i = b.find(b"StreamTitle='")
    if i < 0:
        return
    b = b[i + 13:]
    j = b.find(b"';")
    b = b[:j] if j >= 0 else b.rstrip(b"';")
    try:
        t = b.decode()
    except UnicodeError:
        t = ''.join(chr(c) for c in b)
    t = ' '.join(''.join(c if ord(c) >= 32 else ' ' for c in t).split())
    while len(t.encode()) > 120:
        t = t[:-1]
    if t.strip(' -') == '':
        t = ''
    if t != state['song']:
        state['song'] = t
        now_on()
        tell()


def around():                           # networks nearby, the strongest first
    if state['radio'] > 0:
        return []
    seek_stop()
    names = []
    home.active(True)
    try:
        dog.feed()
        for n in sorted(home.scan(), key=lambda n: -n[3]):
            try:
                t = n[0].decode()
            except UnicodeError:
                continue
            if t and t != NAME and t not in names and '\0' not in t:
                names.append(t)
    finally:
        home.active(False)
        dog.feed()
    return names[:20]


def saved(path):                        # (name, password) of a network, or None
    try:
        with open(path) as f:
            name, _, p = f.read().partition('\n')
            return (name, p) if name else None
    except OSError:
        return None


def plain(n):
    return n.replace('\u2019', "'")


def homes():                            # every network it knows, the last one that worked first
    try:
        with open('/homes') as f:
            return [(n, p) for n, p in json.load(f)]
    except (OSError, ValueError):       # from when there was only one
        return [n for n in (saved('/home'), saved('/spot')) if n]


def keep(l):                            # at most 8; written beside the old list, so losing power loses nothing
    l = l[:8]
    with open('/homes.new', 'w') as f:
        json.dump(l, f)
    os.rename('/homes.new', '/homes')
    state['homes'] = [n[0] for n in l]
    state['home'] = l[0][0] if l else ''


def near():                             # the names of the networks around here
    try:
        dog.feed()
        return [n[0] for n in home.scan()]
    except OSError:
        return []
    finally:
        dog.feed()


def join(n):
    global net, net_at
    net, net_at = n, time.ticks_ms()
    name, p = nets[n]
    try:
        home.disconnect()
    except OSError:
        pass
    state['net'] = name
    try:
        home.connect(name, p) if p else home.connect(name)
    except OSError as e:                # the next look at it tries again
        say('@L', state['station'], repr(e))
    tell()


def joining():                          # not connected: wait, or go on to the next network
    t = time.ticks_diff(time.ticks_ms(), net_at)
    if t < 2000:
        return
    failed = home.status() < 1000       # a reason; from 1000 it is still at it
    if net + 1 < len(nets):
        if failed or t > 25000:
            join(net + 1)
    elif time.ticks_diff(time.ticks_ms(), air_at) > 25000 + 20000 * (len(nets) > 1):
        radio_off(NO_WIFI)
    elif failed:
        join(0)                         # around again: a hotspot may need a moment to show up


def radio_on():
    global link, pins, allowed, sent, tries, air_at, heard_at, nets
    if link:
        return
    nets = []
    for n, p in homes():                # an iPhone's name has a curly apostrophe, a keyboard may type the other
        nets.append((n, p))
        other = n.replace("'", '\u2019') if "'" in n else plain(n)
        if other != n and len(other.encode()) <= 32:
            nets.append((other, p))
    if not nets:
        return radio(NO_HOME)
    seek_stop()
    say('@R ok')
    time.sleep_ms(20)                   # let it leave
    m = machine.mem32
    pins = [m[a] for a in PINS]
    link = machine.UART(1, 460800, tx=16, rx=17, txbuf=8192, rxbuf=2048)
    allowed = sent = tries = 0
    state['net'] = ''
    radio(JOINING)
    home.active(True)
    home.config(pm=network.WLAN.PM_NONE, reconnects=3)
    if len(nets) > 1:                   # those that are here first; a hotspot may wake up later
        here = near()
        nets.sort(key=lambda n: n[0].encode() not in here)
    air_at = heard_at = time.ticks_ms()
    join(0)


def hang_up_air():
    global air, air_head, news, news_every
    if air:
        air.close()
    air, air_head, news, news_every = None, b'', None, 0


def radio_off(why):
    global link, line
    if not link:
        return radio(why)
    hang_up_air()
    web_stop()
    try:
        home.disconnect()
    except OSError:
        pass
    home.active(False)
    radio(why)
    say('@R off')
    link.flush()
    time.sleep_ms(5)
    link.deinit()
    link = None
    for a, v in zip(PINS, pins):
        machine.mem32[a] = v
    line = ''
    while keys.poll(0):                 # what the console made of the fast link
        sys.stdin.buffer.read(1)


def call():
    global air, air_at
    _, host, port, path = STATIONS[state['station']]
    a = socket.getaddrinfo(host, port, 0, socket.SOCK_STREAM)[0][-1]
    dog.feed()
    air = socket.socket()
    air.settimeout(5)
    air.connect(a)
    air.write(b'GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: wifi-radio/1.0\r\nAccept: audio/mpeg\r\nIcy-MetaData: 1\r\n\r\n' % (path.encode(), host.encode()))
    air.setblocking(False)
    air_at = time.ticks_ms()


def again(e):
    global tries, air_at
    say('@L', state['station'], repr(e))
    hang_up_air()
    tries += 1
    air_at = time.ticks_ms()
    if tries > 5:
        radio_off(NO_STATION)
    elif home.isconnected():
        radio(CALLING)
    else:
        radio(JOINING)
        join(0)


def give(n):                            # n bytes of music, already in their place, to the main processor
    global sent
    room[0], room[1], room[2], room[3] = 1, 254, n & 255, n >> 8
    room[4] = ~(room[2] + room[3]) & 255
    link.write(music[:5 + n])
    sent += n


def play():                             # a little of the radio's work
    global air_head, air_at, tries, news, news_every, news_left, news_size
    now = time.ticks_ms()
    if time.ticks_diff(now, heard_at) > 5000:
        return radio_off(OFF)           # nobody is listening to us
    if not air:
        if not home.isconnected():
            joining()
        elif not tries or time.ticks_diff(now, air_at) > 1500:
            radio(CALLING)
            if zone and ahead is None and not tries and not asked:
                time_ask()
            try:
                call()
            except OSError as e:
                again(e)
        return
    try:
        if state['radio'] != PLAYING:
            b = air.recv(256)
            if b:
                air_head += b
                i = air_head.find(b'\r\n\r\n')
                if i < 0 and len(air_head) < 3000:
                    return
                if i < 0 or b' 200' not in air_head.split(b'\r\n')[0]:
                    raise OSError('answer ' + str(air_head[:16]))
                for h in air_head[:i].split(b'\r\n'):
                    k, _, v = h.partition(b':')
                    if k.lower() == b'icy-metaint':
                        news_every = news_left = int(v)
                b, air_head = air_head[i + 4:], b''
                if news_every and news_every < 3000:
                    raise OSError('too many names')
                if b:                   # the first of the music
                    music[5:5 + len(b)] = b
                    give(len(b))
                    news_left -= len(b)
                radio(PLAYING)
                if nets[net][0] != state['home']:            # this one first, next time
                    keep([nets[net]] + [n for n in homes() if plain(n[0]) != plain(nets[net][0])])
                air_at = now
        for _ in range(6):
            if state['radio'] != PLAYING:
                break
            if news_every and not news_left:
                if news is None:
                    b = air.recv(1)
                    if not b:
                        raise OSError('ended')
                    news, news_size = b'', b[0] * 16
                while len(news) < news_size:
                    b = air.recv(news_size - len(news))
                    if not b:
                        raise OSError('ended')
                    news += b
                if news:
                    song(news)
                news, news_left = None, news_every
            n = min(1024, allowed - sent)
            if n < 256:
                air_at = now
                break
            if news_every:
                n = min(n, news_left)
            n = air.readinto(music[5:5 + n])
            if n is None:
                break
            if not n:
                raise OSError('ended')
            give(n)
            news_left -= n
            air_at, tries = now, 0
    except OSError as e:
        if e.errno != errno.EAGAIN:
            return again(e)
    if time.ticks_diff(now, air_at) > 8000:
        again(OSError('silent'))


dog = machine.WDT(timeout=15000)         # a freeze restarts the module; the main processor then starts it


wait = select.poll()


def run():
    global zone
    place_load()
    micropython.kbd_intr(-1)
    network_on()
    state['homes'] = [n[0] for n in homes()]
    state['home'] = (state['homes'] or [''])[0]
    try:
        with open('/station') as f:
            state['station'] = int(f.read()) % len(STATIONS)
    except (OSError, ValueError):
        pass
    try:
        with open('/zone') as f:
            z = json.load(f)
        if zone_ok(z):
            zone = z
    except (OSError, ValueError, TypeError):
        pass
    door = socket.socket()
    door.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    door.bind(('0.0.0.0', 80))
    door.listen(4)
    door.setblocking(False)
    wait.register(door, select.POLLIN)
    while True:
        for s, _ in wait.poll(4 if link else 20):
            try:
                p = [p for p in phones if p[0] is s]
                if p:
                    try:
                        listen(p[0])
                    except OSError:
                        hang_up(p[0])
                elif s is door:
                    c, _ = door.accept()
                    keep = False
                    try:
                        keep = serve(c)
                    finally:
                        if not keep:
                            c.close()
            except (OSError, ValueError, UnicodeError, IndexError):
                pass
        words()
        if link:
            play()
        clock()
        beat()
        if time.ticks_diff(time.ticks_ms(), told_at) > 3000:
            now_on()
        for p in list(phones):
            if time.ticks_diff(time.ticks_ms(), p[2]) > 10000:
                hang_up(p)              # walked away
        if state['ok'] and time.ticks_diff(time.ticks_ms(), heard_at) > 8000:
            state['ok'] = False
            tell()
        dog.feed()
        gc.collect()


try:
    run()
except KeyboardInterrupt:               # @Q: back to the console, with the dog still fed
    radio_off(OFF)
    seek_stop()
    micropython.kbd_intr(3)
    ap.active(False)
    feeder = machine.Timer(0, period=3000, callback=lambda t: dog.feed())
    say('@Q')
except BaseException as e:
    say('@E', repr(e))
    time.sleep_ms(100)
    machine.reset()

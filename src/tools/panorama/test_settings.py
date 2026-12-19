"""Change every enabled Panorama option in an APFS copy and verify a fresh process."""
import argparse
import json
import math
import os
from pathlib import Path
import re
import secrets
import socket
import subprocess
import time

from PIL import Image

from test_client import connect, isolated_game


def compare(expected, actual):
    def same(a, b):
        try:
            return math.isclose(float(a), float(b), abs_tol=1e-5)
        except (TypeError, ValueError):
            return a == b
    return {k: [v, actual.get(k)] for k, v in expected.items() if not same(v, actual.get(k))}


def exercise_bindings(send, wait, check):
    # Only called inside isolated_game. Assign distinct keys to each action
    # so a stale row or a mix-up between input devices cannot go unnoticed.
    send('pano_key key_bindings')
    original = json.loads(wait('[Panorama] log KEYS0 '))
    keyboard = list('ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789') + [f'F{i}' for i in range(1, 13)]
    keyboard += ['MOUSE1', 'MOUSE2', 'MWHEELUP', 'MWHEELDOWN']
    joystick = [f'JOY{i}' for i in range(1, 26)]
    mapping = {}
    for prefix, keys in (('', keyboard), ('pad:', joystick)):
        actions = [k for k in original if k.startswith('pad:') == bool(prefix)]
        if len(actions) != len(keys):
            raise RuntimeError(f'Expected {len(keys)} bindings for {prefix or "keyboard"}')
        mapping.update(zip(actions, keys))
    send('pano_key key_escape', .7)
    commands = []
    for action, key in mapping.items():
        name = action.removeprefix('pad:')
        if not re.fullmatch(r'[+]?\w+', name, re.ASCII):
            raise ValueError('Invalid action in the settings layout')
        commands.append(f'bind "{key}" "{name}"')
    # unbindall explicitly preserves Escape and the backquote. Avoid
    # testing the first of two keys for toggleconsole.
    send('unbindall; unbind "`"')
    for start in range(0, len(commands), 8):
        send(';'.join(commands[start:start+8]), .15)
    send('pano_activate MainMenuNavBarSettings', 1)
    send('pano_key key_bindings')
    check('key labels', mapping, json.loads(wait('[Panorama] log KEYS1 ')))


def session(game, output, phase, previous, streaming):
    password = secrets.token_hex(16)
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    env = dict(os.environ, SDL_MAC_BACKGROUND_APP='1',
               DYLD_LIBRARY_PATH=f'{game}/bin/osx64:{game}/csgo/bin/osx64:/opt/homebrew/lib')
    cmd = ['./csgo_osx64', '-game', str(game/'csgo'), '-metal', '-metal_async_present',
           '-insecure', '-novid', '-nobreakpad', '-nosound', '-windowed', '-negx', '1120',
           '-w', '1280', '-h', '800', '-netconport', str(port), '-netconpassword', password,
           '-port', '28085', '-clientport', '28086', '-language', 'schinese', '+sv_lan', '1',
           '+cl_panorama_source', '1']
    path = output / (phase + '.log')
    failures = {}
    with path.open('wb') as log:
        proc = subprocess.Popen(cmd, cwd=game, env=env, stdout=log, stderr=subprocess.STDOUT)
        try:
            with connect(proc, port) as sock:
                def send(line, delay=.35):
                    sock.sendall((line+'\r\n').encode())
                    end = time.monotonic()+delay
                    reply = bytearray()
                    while time.monotonic()<end:
                        sock.settimeout(max(.001, end-time.monotonic()))
                        try:
                            block = sock.recv(65536)
                        except socket.timeout:
                            break
                        if not block:
                            raise RuntimeError('Console closed during '+line)
                        reply.extend(block)
                    return reply.decode(errors='replace')

                def wait(marker):
                    end = time.monotonic()+50
                    while time.monotonic()<end:
                        text = path.read_text(errors='replace')
                        if '[Panorama] input failed' in text or '[Panorama] log ERROR' in text:
                            raise RuntimeError(f'Panel error in {path}')
                        for line in text.splitlines():
                            if marker in line:
                                return line.split(marker, 1)[1]
                        time.sleep(.12)
                    raise RuntimeError('Timed out waiting for '+marker)

                def engine(keys):
                    values = {}
                    keys = ['cl_panorama_background' if k=='ui_mainmenu_bkgnd_movie' else k for k in keys]
                    if not all(re.fullmatch('[a-z0-9_]+', name) for name in keys):
                        raise ValueError('Unexpected option name')
                    for start in range(0, len(keys), 9):
                        text = send(';'.join(keys[start:start+9]))
                        values.update(re.findall(r'"(\w+)" = "([^"]*)"', text))
                    values['ui_mainmenu_bkgnd_movie'] = values.pop('cl_panorama_background', None)
                    return values

                def check(name, expected, actual):
                    diff = compare(expected, actual)
                    print(phase, name, len(expected), diff or 'OK', flush=True)
                    if diff:
                        failures[name] = diff

                send('PASS '+password)
                wait('[Panorama] log model JsMainmenu_Vanity')
                send('pano_key key_enter')
                # Both the console shortcut and the navigation button used in
                # the binding test must reach this same Panorama document.
                send('rocket_settings', 1)
                wait('[Panorama] log keyboard ')
                send('pano_key key_read')
                opened = json.loads(wait('[Panorama] log SETTINGS '))
                names = list(opened['current']) + ['ui_mainmenu_bkgnd_movie']
                live = engine(names)
                send('pano_key key_preview', .7)
                snap = game / 'csgo/screenshots/source_mainmenu.tiff'
                snap.unlink(missing_ok=True)
                send('pano_snapshot', .5)
                wait('[Panorama] saved ')
                with Image.open(snap) as image:
                    image.save(output / (phase + '_crosshair.png'))
                    lo, hi = image.convert('L').getextrema()
                    if hi-lo < 60:
                        failures['crosshair preview'] = 'Blank settings snapshot'
                check('load', live, opened['rows'])
                check('coverage', dict.fromkeys(names, 1), dict.fromkeys(opened['rows'], 1))
                if previous:
                    check('restart', previous, live)
                    check('streaming restart', streaming, engine(streaming))
                    send('pano_key key_reset', 1.2)
                    info = json.loads(wait('[Panorama] log RESTORED '))
                    expected = {**live, **info['restored']}
                else:
                    send('pano_key key_edit', 1.8)
                    info = json.loads(wait('[Panorama] log EDITED '))
                    expected = info['edited']
                    check('edited keys', dict.fromkeys(names, 1), dict.fromkeys(expected, 1))
                check('display', expected, info['rows'])
                check('engine', expected, engine(names))
                if previous:
                    for i in range(64):
                        send('pano_key key_limits', 1.2 if i<2 else .35)
                        data = json.loads(wait(f'[Panorama] log LIMITS{i} '))
                        options = data['expected']
                        check(f'limits {i} display', options, data['rows'])
                        check(f'limits {i} engine', options, engine(options))
                        if not data['more']:
                            break
                    else:
                        raise RuntimeError('Too many dropdown entries')
                    exercise_bindings(send, wait, check)
                    send('pano_key key_video', .8)
                    video = json.loads(wait('[Panorama] log VIDEO '))
                    target = video['expected']
                    check('streaming reload in settings', streaming, video['current'])
                    if len(target) != 13 or not {'r_player_visibility_mode', 'mat_texturestreaming', 'mat_enable_uber_shaders'} <= target.keys():
                        failures['video coverage'] = sorted(target)
                    edges = {'safezonex': .92, 'safezoney': .88}
                    check('HUD edges', edges, engine(edges))
                    check('draft before apply', video['current'], engine(target))
                    send('pano_activate BtnApplyVideoSettings', 1.5)
                    check('video engine', target, engine(target))
                    send('pano_key key_video_read')
                    check('video display', target, json.loads(wait('[Panorama] log APPLIED ')))
                else:
                    send('pano_key key_streaming', .8)
                    streaming['mat_texturestreaming'] = int(wait('[Panorama] log STREAMING '))
                    send('pano_activate BtnApplyVideoSettings', 1.5)
                    check('streaming engine', streaming, engine(streaming))
                sock.sendall(b'quit\r\n')
            if proc.wait(timeout=40):
                raise RuntimeError(f'Client exited with {proc.returncode}')
        finally:
            if proc.poll() is None:
                proc.kill()
                proc.wait()
    return expected, failures


def run(source, output):
    output.mkdir(parents=True, exist_ok=True)
    with isolated_game(source, output) as game:
        site = game/'csgo/rocketui/legacy'
        controls = site/'controls.js'
        if not controls.resolve().is_relative_to(game):
            raise RuntimeError('Test requires a local runtime copy')
        with controls.open('a') as file:
            file.write('\n'+Path(__file__).with_suffix('.js').read_text())
        streaming = {}
        values, first = session(game, output, 'edit', None, streaming)
        _, second = session(game, output, 'reload', values, streaming)
        report = dict(count=len(values), keys=sorted(values), edit=first, reload=second)
        (output/'result.json').write_text(json.dumps(report, indent=2)+'\n')
        if first or second:
            raise RuntimeError('See result.json for mismatches')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    run(args.game.resolve(), args.output.resolve())

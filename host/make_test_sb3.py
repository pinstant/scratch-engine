"""Write a small Scratch 3 test project (our own art and sound) for the engine:
say, pen drawing, a beep, a variable monitor, the right arrow key and a sprite click.
Usage: python host/make_test_sb3.py out.sb3"""
import hashlib, io, json, math, struct, sys, wave, zipfile

BACKDROP = b'''<svg xmlns="http://www.w3.org/2000/svg" width="480" height="360" viewBox="0 0 480 360">
<rect width="480" height="360" fill="#dff3ff"/><rect y="300" width="480" height="60" fill="#8fd18f"/></svg>'''
BALL = b'''<svg xmlns="http://www.w3.org/2000/svg" width="60" height="60" viewBox="0 0 60 60">
<circle cx="30" cy="30" r="28" fill="#ff8a00" stroke="#7a3d00" stroke-width="3"/>
<rect x="27" y="4" width="6" height="26" fill="#7a3d00"/></svg>'''


def beep():
    rate, n = 22050, 22050 * 3 // 10
    buf = io.BytesIO()
    w = wave.open(buf, 'wb')
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
    w.writeframes(b''.join(struct.pack('<h', int(12000 * math.sin(2 * math.pi * 440 * i / rate) * (1 - i / n))) for i in range(n)))
    w.close()
    return buf.getvalue(), rate, n


def asset(data, ext):
    md5 = hashlib.md5(data).hexdigest()
    return md5, f'{md5}.{ext}'


blocks = {}
def blk(bid, opcode, nxt=None, parent=None, inputs=None, fields=None, top=False, shadow=False, x=0, y=0):
    b = {'opcode': opcode, 'next': nxt, 'parent': parent, 'inputs': inputs or {}, 'fields': fields or {},
         'shadow': shadow, 'topLevel': top}
    if top:
        b['x'], b['y'] = x, y
    blocks[bid] = b

num = lambda v: [1, [4, str(v)]]
txt = lambda v: [1, [10, str(v)]]
VAR = 'var-score'

# when flag clicked: draw a pen spiral while saying hello, beep
blk('f0', 'event_whenflagclicked', 'f1', top=True, x=0, y=0)
blk('f1', 'motion_gotoxy', 'f2', 'f0', {'X': num(0), 'Y': num(0)})
blk('f2', 'data_setvariableto', 'f3', 'f1', {'VALUE': txt(0)}, {'VARIABLE': ['score', VAR]})
blk('f3', 'pen_clear', 'f4', 'f2')
blk('f4', 'pen_setPenColorToColor', 'f5', 'f3', {'COLOR': [1, [9, '#1060ff']]})
blk('f5', 'pen_setPenSizeTo', 'f6', 'f4', {'SIZE': num(4)})
blk('f6', 'pen_penDown', 'f7', 'f5')
blk('f7', 'looks_say', 'f8', 'f6', {'MESSAGE': txt('Hello Pinstant!')})
blk('f8', 'sound_play', 'f9', 'f7', {'SOUND_MENU': [1, 'fm']})
blk('fm', 'sound_sounds_menu', None, 'f8', fields={'SOUND_MENU': ['beep', None]}, shadow=True)
blk('f9', 'control_repeat', 'f12', 'f8', {'TIMES': [1, [6, '60']], 'SUBSTACK': [2, 'f10']})
blk('f10', 'motion_movesteps', 'f11', 'f9', {'STEPS': num(4)})
blk('f11', 'motion_turnright', None, 'f10', {'DEGREES': num(6)})
blk('f12', 'pen_penUp', 'f13', 'f9')
blk('f13', 'looks_say', 'f14', 'f12', {'MESSAGE': txt('Press right or click me')})
blk('f14', 'sound_play', None, 'f13', {'SOUND_MENU': [1, 'fm2']})
blk('fm2', 'sound_sounds_menu', None, 'f14', fields={'SOUND_MENU': ['beep', None]}, shadow=True)
# when right arrow pressed: move right, score + 1
blk('k0', 'event_whenkeypressed', 'k1', fields={'KEY_OPTION': ['right arrow', None]}, top=True, x=400, y=0)
blk('k1', 'motion_changexby', 'k2', 'k0', {'DX': num(20)})
blk('k2', 'data_changevariableby', None, 'k1', {'VALUE': num(1)}, {'VARIABLE': ['score', VAR]})
# when this sprite clicked: change colour, say so
blk('c0', 'event_whenthisspriteclicked', 'c1', top=True, x=400, y=300)
blk('c1', 'looks_changeeffectby', 'c2', 'c0', {'CHANGE': num(50)}, {'EFFECT': ['COLOR', None]})
blk('c2', 'looks_say', None, 'c1', {'MESSAGE': txt('Clicked!')})

wav, rate, count = beep()
bd_id, bd_name = asset(BACKDROP, 'svg')
ball_id, ball_name = asset(BALL, 'svg')
snd_id, snd_name = asset(wav, 'wav')
project = {
    'targets': [
        {'isStage': True, 'name': 'Stage', 'variables': {VAR: ['score', 0]}, 'lists': {}, 'broadcasts': {},
         'blocks': {}, 'comments': {}, 'currentCostume': 0,
         'costumes': [{'name': 'sky', 'dataFormat': 'svg', 'assetId': bd_id, 'md5ext': bd_name,
                       'rotationCenterX': 240, 'rotationCenterY': 180}],
         'sounds': [], 'volume': 100, 'layerOrder': 0, 'tempo': 60, 'videoTransparency': 50,
         'videoState': 'on', 'textToSpeechLanguage': None},
        {'isStage': False, 'name': 'Ball', 'variables': {}, 'lists': {}, 'broadcasts': {}, 'blocks': blocks,
         'comments': {}, 'currentCostume': 0,
         'costumes': [{'name': 'ball', 'dataFormat': 'svg', 'assetId': ball_id, 'md5ext': ball_name,
                       'rotationCenterX': 30, 'rotationCenterY': 30}],
         'sounds': [{'name': 'beep', 'assetId': snd_id, 'dataFormat': 'wav', 'format': '', 'rate': rate,
                     'sampleCount': count, 'md5ext': snd_name}],
         'volume': 100, 'layerOrder': 1, 'visible': True, 'x': 0, 'y': 0, 'size': 100, 'direction': 90,
         'draggable': False, 'rotationStyle': 'all around'},
    ],
    'monitors': [{'id': VAR, 'mode': 'default', 'opcode': 'data_variable', 'params': {'VARIABLE': 'score'},
                  'spriteName': None, 'value': 0, 'width': 0, 'height': 0, 'x': 5, 'y': 5, 'visible': True,
                  'sliderMin': 0, 'sliderMax': 100, 'isDiscrete': True}],
    'extensions': ['pen'],
    'meta': {'semver': '3.0.0', 'vm': '0.2.0', 'agent': 'pinstant test'},
}
with zipfile.ZipFile(sys.argv[1], 'w', zipfile.ZIP_DEFLATED) as z:
    z.writestr('project.json', json.dumps(project))
    z.writestr(bd_name, BACKDROP)
    z.writestr(ball_name, BALL)
    z.writestr(snd_name, wav)
print('wrote', sys.argv[1])

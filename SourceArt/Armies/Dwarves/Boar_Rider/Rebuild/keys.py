"""Write keys.json: the key poses of every action. Hooves follow each gait's footfall order; the rider is posed by hand.

python3 Rebuild/keys.py
"""
import json
from pathlib import Path

OUT = [-.6, 1.2, 0]                # strike and forearm direction while carrying: forward and a little out
CARRY = [[-25, 19, -15], [-.12, -.05, 1], [-1, -.7, -.5], OUT]
REINS = ['strap', [1, -.5, -.3]]


def hoof(phase, stance, stride, lift, toe):
    """Sole offset and toe-down angle. On the ground it travels straight back; in the air it swings forward."""
    phase %= 1
    if phase < stance:
        share = phase / stance
        return [[0, round(stride * (.5 - share), 1), 0], round(max(0, share - .7) / .3 * toe, 1)]
    share = (phase - stance) / (1 - stance)
    ease = share * share * (3 - 2 * share)
    up = 4 * share * (1 - share)
    return [[0, round(stride * (ease - .5), 1), round(lift * up, 1)], round(toe * (1 - share) ** 1.5 * (1 + share), 1)]


def gait(starts, share, **how):
    return {leg: hoof(share - start, **how) for leg, start in starts.items()}


WALK = {'hind_l': 0, 'fore_l': .25, 'hind_r': .5, 'fore_r': .75}   # one hoof at a time, hind before fore on each side
RUN = {'hind_r': 0, 'hind_l': .1, 'fore_r': .45, 'fore_l': .55}    # gallop: hind pair, then fore pair, then all in the air


def walk(at):
    return gait(WALK, at, stance=.66, stride=32, lift=7, toe=32)


def run(at):
    return gait(RUN, at, stance=.3, stride=38, lift=13, toe=55)


KEYS = {
    'Idle': {
        'breath out': {'frame': 1, 'barrel': [[0, 0, -.8], [0, 0, 0]], 'head': [3, 0, 0], 'chest': [7, 0, 0], 'rider_head': [-4, 0, 0], 'hammer': CARRY, 'left': REINS},
        'breath in': {'frame': 31, 'barrel': [[0, 0, -.3], [-.4, 0, 0]], 'head': [-3, 0, 6], 'tail': [0, 0, 12], 'chest': [4, 0, 0], 'rider_head': [-3, 0, -8], 'hammer': [[-25, 18, -13], *CARRY[1:]], 'left': REINS},
    },
    'Walk': {
        name: {'frame': 1 + round(32 * at), 'barrel': [[side * 1.5, 0, up], [pitch, side * 2, 0]], 'head': [nod, 0, 0], 'tail': [0, 0, side * 10], 'hooves': walk(at),
               'hips': [[0, 0, 0], [-pitch, -side * 2, side * 3]], 'chest': [8, -side * 2, -side * 4], 'rider_head': [-5, 0, side * 2], 'hammer': CARRY, 'left': REINS}
        for name, at, side, up, pitch, nod in (('left hind lands', .0, 1, -3, 1, 3), ('left fore lands', .25, 1, -3.6, -1, -2), ('right hind lands', .5, -1, -3, 1, 3), ('right fore lands', .75, -1, -3.6, -1, -2))
    },
    'Run': {
        'hinds land': {'frame': 2, 'barrel': [[0, 0, -4], [-5, 0, 0]], 'head': [0, 0, 0], 'tail': [-25, 0, 0], 'hooves': run(.1), 'hips': [[0, 0, 1], [4, 0, 0]], 'chest': [22, 0, 0], 'rider_head': [-18, 0, 0], 'hammer': [[-23.3, 14.4, -12], [-.24, -.46, 1.21], [-.58, -2.45, -2.05], [-.72, 1.42, -.06]], 'left': REINS},
        'stretched out': {'frame': 9, 'barrel': [[0, 0, -4], [-3, 0, 0]], 'head': [-6, 0, 0], 'tail': [-35, 0, 0], 'hooves': run(.4), 'hips': [[0, 1, 4], [6, 0, 0]], 'chest': [26, 0, 0], 'rider_head': [-24, 0, 0], 'hammer': [[-23.5, 16, -12.3], [-.1, -.35, 1], [-1, -.9, -.6], OUT], 'left': REINS},
        'fores carry': {'frame': 14, 'barrel': [[0, 0, -4.5], [5, 0, 0]], 'head': [7, 0, 0], 'tail': [-15, 0, 0], 'hooves': run(.65), 'hips': [[0, 0, 2], [0, 0, 0]], 'chest': [20, 0, 0], 'rider_head': [-20, 0, 0], 'hammer': [[-24, 19, -13.5], [-.12, -.1, 1], [-1, -.9, -.6], OUT], 'left': REINS},
        'gathered in the air': {'frame': 20, 'barrel': [[0, 0, 1], [3, 0, 0]], 'head': [4, 0, 0], 'tail': [-20, 0, 0], 'hooves': run(.93), 'hips': [[0, 0, 0], [-3, 0, 0]], 'chest': [16, 0, 0], 'rider_head': [-12, 0, 0], 'hammer': [[-24.4, 16.5, -14], [-.22, -.34, 1.18], [-1.7, -.49, -1.9], [-.9, 1.58, .04]], 'left': REINS},
    },
    'Guard': {
        'ready': {'frame': 1, 'barrel': [[0, -2, -5], [3, 0, 0]], 'head': [12, 0, 0], 'tail': [-20, 0, 0], 'hooves': {'fore_r': [[-3, 5, 0], 0], 'fore_l': [[3, -3, 0], 0], 'hind_r': [[-3, -5, 0], 0], 'hind_l': [[3, 2, 0], 0]},
                  'hips': [[0, 0, 0], [4, 0, 0]], 'chest': [14, 0, -16], 'rider_head': [-14, 0, 16], 'raise': [12, 0], 'hammer': [[-25.5, 13, 13.5], [.2, -.44, 1.1], [-1.1, -.4, -.1], [-.5, 1.1, .9]], 'left': REINS},
    },
    'Chop': {
        'windup': {'frame': 11, 'barrel': [[0, -3, -5], [-4, 0, 0]], 'head': [14, 0, -6], 'tail': [-25, 0, 0], 'hooves': {}, 'hips': [[0, 0, 4], [-4, 0, 0]], 'chest': [-10, -6, -26], 'rider_head': [6, 4, 24], 'raise': [26, 0],
                   'hammer': [[-13.5, -3.6, 29.9], [.19, -1.48, .43], [-2.5, .5, -1.5], [-.09, 1, 1.6]], 'left': REINS},
        'hit': {'frame': 16, 'barrel': [[0, 7, -3], [3, 0, 0]], 'head': [-14, 0, 6], 'tail': [-30, 0, 0], 'hooves': {'fore_r': [[0, 12, 0], 0], 'fore_l': [[0, 9, 0], 0]}, 'hips': [[-1, 3, 4], [10, -3, 0]], 'chest': [24, -8, 14], 'rider_head': [-20, 6, -8], 'raise': [10, 0],
                'hammer': [[-21.4, 26.6, -16.2], [-1.32, 1.42, .23], [-3.32, -.23, 3.02], [-.68, .05, -1.96]], 'left': REINS},
        'follow-through': {'frame': 20, 'barrel': [[0, 8, -4], [4, 0, 0]], 'head': [-20, 0, 0], 'tail': [-20, 0, 0], 'hooves': {'fore_r': [[0, 12, 0], 0], 'fore_l': [[0, 9, 0], 0]}, 'hips': [[-2, 3, 1], [10, -5, 0]], 'chest': [32, -14, 18], 'rider_head': [-26, 8, -10],
                           'hammer': [[-19.5, 23.3, -23.5], [-.82, .67, -.26], [-2.81, .49, 2.92], [-.62, -.84, -2.43]], 'left': REINS},
        'recovery': {'frame': 27, 'barrel': [[0, 2, -2], [1, 0, 0]], 'head': [-4, 0, 0], 'hooves': {}, 'hips': [[0, 1, 0], [4, 0, 0]], 'chest': [16, -4, 0], 'rider_head': [-12, 0, 0], 'hammer': [[-28.4, 20.4, -15.8], [-.23, .48, .8], [-1.4, -1.5, .4], [-.44, .79, -.23]], 'left': REINS},
    },
    'Hit': {
        'thrown back': {'frame': 5, 'barrel': [[0, -3, -5], [-4, 3, 0]], 'head': [-12, 0, 16], 'tail': [20, 0, 0], 'hooves': {}, 'hips': [[1, -2, 1], [-6, 4, 0]], 'chest': [-14, 8, 16], 'rider_head': [-14, 6, 10], 'raise': [10, 0], 'hammer': [[-30.3, 4.6, 2], [-.99, -.64, 1.46], [-1.5, -2.6, -.3], [-1.55, 1.1, 0]], 'left': [[25, 22, 2], [1, -.3, -.4]]},
        'settling': {'frame': 11, 'barrel': [[0, -1, -3], [2, 0, 0]], 'head': [10, 0, 0], 'hooves': {}, 'hips': [[0, 0, 0], [3, 0, 0]], 'chest': [18, 0, -4], 'rider_head': [-4, 0, 0], 'hammer': CARRY, 'left': REINS},
    },
    'Death': {
        'struck': {'frame': 6, 'barrel': [[0, -3, -6], [-5, 0, 0]], 'head': [-22, 0, 10], 'hooves': {}, 'hips': [[0, -1, 1], [-6, 0, 0]], 'chest': [-14, 0, 12], 'rider_head': [-16, 0, 0], 'hammer': [[-30.6, 4.1, 2.1], [-.27, -.14, .52], [-.9, -2.1, 1.5], [-1.5, .8, 0]], 'left': [[25, 20, 6], [1, -.3, -.4]]},
        'front collapses': {'frame': 17, 'barrel': [[2, 8, -16], [16, 6, 0]], 'head': [-6, 0, 12], 'tail': [-10, 0, 0], 'hooves': {'fore_r': [[0, -20, 6], 80], 'fore_l': [[0, -22, 7], 80], 'hind_r': [[0, 2, 0], 0], 'hind_l': [[0, 2, 0], 0]}, 'hips': [[0, 2, 1], [8, 0, 0]], 'chest': [34, 8, 0], 'rider_head': [14, 0, 0], 'hammer': [[-26.2, 19.4, -16.1], [-.51, .66, .52], [-1.8, -2, 1.4], [-1.06, 1.77, -1]], 'left': REINS},
        'on its side': {'frame': 31, 'lying': True, 'barrel': [[30, 4, 0], [0, 84, 0]], 'head': [6, 6, 0], 'tail': [10, 0, 0], 'hooves': {'fore_r': [[0, 6, 6], 20], 'fore_l': [[0, -8, 4], 30], 'hind_r': [[0, -8, 6], 20], 'hind_l': [[0, 4, 3], 10]}, 'hips': [[2, 0, 0], [6, 0, 0]], 'chest': [24, 4, 0], 'rider_head': [22, 6, 0],
                        'hammer': [[13.5, 32.9, -15.3], [-.18, .77, -.83], [-2.1, .85, 1.7], [.6, -2.5, -2.5]], 'left': [[10, 26, 10], [0, .4, -1]]},
    },
}

if __name__ == '__main__':
    Path(__file__).with_name('keys.json').write_text(json.dumps(KEYS, indent=1) + '\n')

"""Write keys.json: the key poses of every action. Hooves follow each gait's footfall order; the rider is posed by hand.

python3 Rebuild/keys.py
"""
import json
from pathlib import Path

OUT = [-.6, 1.2, 0]                # strike and forearm direction while carrying: forward and a little out
CARRY = [[-25, 19, -15], [-.12, -.05, 1], [-1, -.7, -.5], OUT]
REINS = ['strap', [1, -.5, -.3]]


def hoof(phase, stance, stride, lift, toe, roll=.7):
    """Sole offset and toe-down angle. On the ground it travels straight back; in the air it swings forward."""
    phase %= 1
    if phase < stance:
        share = phase / stance
        return [[0, round(stride * (.5 - share), 1), 0], round(max(0, share - roll) / (1 - roll) * toe, 1)]
    share = (phase - stance) / (1 - stance)
    ease = share * share * (3 - 2 * share)
    up = 4 * share * (1 - share)
    return [[0, round(stride * (ease - .5), 1), round(lift * up, 1)], round(toe * (1 - share) ** 1.5 * (1 + share), 1)]


def gait(starts, share, **how):
    return {leg: hoof(share - start, **how) for leg, start in starts.items()}


ROLL = .5                                                            # share of a gallop stance before the hoof tips onto its toe
WALK = {'hind_l': 0, 'fore_l': .25, 'hind_r': .5, 'fore_r': .75}   # one hoof at a time, hind before fore on each side
RUN = {'hind_r': 0, 'hind_l': .1, 'fore_r': .45, 'fore_l': .55}    # gallop: hind pair, then fore pair, then all in the air


def walk(at):
    return gait(WALK, at, stance=.66, stride=32, lift=7, toe=32)


def run(at):
    made = gait(RUN, at, stance=.3, stride=38, lift=16, toe=55, roll=ROLL)
    made['fore_r'][0][1] = round(made['fore_r'][0][1] - 6, 1)  # the boar's right hip sits forward; it cannot reach further
    return made


KEYS = {
    'Idle': {
        'breath out': {'frame': 1, 'barrel': [[0, 0, -.8], [0, 0, 0]], 'head': [3, 0, 0], 'chest': [7, 0, 0], 'rider_head': [-4, 0, 0], 'hammer': CARRY, 'left': REINS},
        'breath in': {'frame': 31, 'barrel': [[0, 0, -.3], [-.4, 0, 0]], 'head': [-3, 0, 6], 'tail': [0, 0, 12], 'chest': [0, 0, 0], 'raise': [7, 7], 'rider_head': [-3, 0, -8], 'hammer': [[-25, 18, -13], *CARRY[1:]], 'left': REINS},
    },
    'Walk': {
        name: {'frame': 1 + round(32 * at), 'barrel': [[side * 1.5, 0, up], [pitch, side * 2, 0]], 'head': [nod, 0, 0], 'tail': [0, 0, side * 10], 'hooves': walk(at),
               'hips': [[0, 0, 0], [-pitch, -side * 2, side * 3]], 'chest': [8, -side * 2, -side * 4], 'rider_head': [-5, 0, side * 2], 'hammer': CARRY, 'left': REINS}
        for name, at, side, up, pitch, nod in (('left hind lands', .0, 1, -3, 1, 3), ('left fore lands', .25, 1, -3.6, -1, -2), ('right hind lands', .5, -1, -3, 1, 3), ('right fore lands', .75, -1, -3.6, -1, -2))
    },
    'Run': {
        'hinds land': {'frame': 3, 'barrel': [[0, 0, -4], [-5, 0, 0]], 'head': [0, 0, 0], 'tail': [-25, 0, 0], 'hooves': run(.1), 'hips': [[0, 0, 1], [4, 0, 0]], 'chest': [36, 0, -6], 'rider_head': [-32, 0, 0], 'hammer': [[-22.4, 8.6, -14.2], [-.85, -.94, .81], [-.87, -2.28, -1.2], [-.83, .94, -.2]], 'left': REINS},
        'stretched out': {'frame': 9, 'barrel': [[0, 0, -4], [-3, 0, 0]], 'head': [-6, 0, 0], 'tail': [-35, 0, 0], 'hooves': run(.4), 'hips': [[0, 1, 4], [6, 0, 0]], 'chest': [44, 0, -6], 'rider_head': [-40, 0, 0], 'hammer': [[-27.2, 9.8, -14.9], [-.97, -1.29, 1.02], [1.15, -1.48, .49], [-1.2, 1.27, -.26]], 'left': REINS},
        'fores carry': {'frame': 14, 'barrel': [[0, 0, -4.5], [5, 0, 0]], 'head': [7, 0, 0], 'tail': [-15, 0, 0], 'hooves': run(.65), 'hips': [[0, 0, 2], [0, 0, 0]], 'chest': [36, 0, -6], 'rider_head': [-34, 0, 0], 'hammer': [[-26.7, 10.5, -14], [-1.19, -1.58, 1.29], [-3.15, -6.22, -.78], [-1.42, 1.62, -.74]], 'left': REINS},
        'gathered in the air': {'frame': 19, 'barrel': [[0, 0, 5], [3, 0, 0]], 'head': [4, 0, 0], 'tail': [-20, 0, 0], 'hooves': run(.9), 'hips': [[0, 0, 0], [-3, 0, 0]], 'chest': [32, 0, -6], 'rider_head': [-28, 0, 0], 'hammer': [[-24.9, 8.8, -14.7], [-.83, -1.12, .71], [-1.48, -1.05, -1.35], [-1.75, 1.31, -.71]], 'left': REINS},
    },
    'Guard': {
        'ready': {'frame': 1, 'barrel': [[0, -2, -5], [3, 0, 0]], 'head': [12, 0, 0], 'tail': [-20, 0, 0], 'hooves': {'fore_r': [[-3, 5, 0], 0], 'fore_l': [[3, -3, 0], 0], 'hind_r': [[-3, -5, 0], 0], 'hind_l': [[3, 2, 0], 0]},
                  'hips': [[0, 0, 0], [4, 0, 0]], 'chest': [14, 0, -16], 'rider_head': [-14, 0, 16], 'raise': [12, 0], 'hammer': [[-25.5, 13, 13.5], [.2, -.44, 1.1], [-1.1, -.4, -.1], [-.5, 1.1, .9]], 'left': REINS},
    },
    'Chop': {
        'windup': {'frame': 11, 'barrel': [[0, -3, -5], [-4, 0, 0]], 'head': [14, 0, -6], 'tail': [-25, 0, 0], 'hooves': {}, 'hips': [[0, 0, 4], [-4, 0, 0]], 'chest': [-10, -6, -26], 'rider_head': [6, 4, 24], 'raise': [26, 0],
                   'hammer': [[-25.1, -.5, 27], [-.5, -.93, .37], [-1.77, -2.37, .97], [-.74, 1.14, .91]], 'left': REINS},
        'hit': {'frame': 16, 'barrel': [[0, 7, -3], [3, 0, 0]], 'head': [-14, 0, 6], 'tail': [-30, 0, 0], 'hooves': {'fore_r': [[0, 12, 0], 0], 'fore_l': [[0, 9, 0], 0]}, 'hips': [[-1, 3, 4], [10, -3, 0]], 'chest': [24, -8, 14], 'rider_head': [-20, 6, -8], 'raise': [10, 0],
                'hammer': [[-21.4, 26.6, -16.2], [-1.32, 1.42, .23], [-3.32, -.23, 3.02], [-.68, .05, -1.96]], 'left': REINS},
        'follow-through': {'frame': 20, 'barrel': [[0, 8, -4], [4, 0, 0]], 'head': [-20, 0, 0], 'tail': [-20, 0, 0], 'hooves': {'fore_r': [[0, 12, 0], 0], 'fore_l': [[0, 9, 0], 0]}, 'hips': [[-2, 3, 1], [10, -5, 0]], 'chest': [32, -14, 18], 'rider_head': [-26, 8, -10],
                           'hammer': [[-19.5, 23.3, -23.5], [-.82, .67, -.26], [-2.81, .49, 2.92], [-.62, -.84, -2.43]], 'left': REINS},
        'recovery': {'frame': 27, 'barrel': [[0, 2, -2], [1, 0, 0]], 'head': [-4, 0, 0], 'hooves': {}, 'hips': [[0, 1, 0], [4, 0, 0]], 'chest': [16, -4, 0], 'rider_head': [-12, 0, 0], 'hammer': [[-28.4, 20.4, -15.8], [-.23, .48, .8], [-1.4, -1.5, .4], [-.44, .79, -.23]], 'left': REINS},
    },
    'Hit': {
        'thrown back': {'frame': 5, 'barrel': [[0, -3, -5], [-4, 3, 0]], 'head': [-12, 0, 16], 'tail': [20, 0, 0], 'hooves': {}, 'hips': [[1, -2, 1], [-6, 4, 0]], 'chest': [-14, 8, 16], 'rider_head': [-14, 6, 10], 'raise': [10, 0], 'hammer': [[-30.3, 4.6, 2], [-.99, -.64, 1.46], [-1.5, -2.6, -.3], [-1.55, 1.1, 0]], 'left': [[31, 24, -3], [1, -.3, -.4]]},
        'settling': {'frame': 11, 'barrel': [[0, -1, -3], [2, 0, 0]], 'head': [10, 0, 0], 'hooves': {}, 'hips': [[0, 0, 0], [3, 0, 0]], 'chest': [18, 0, -4], 'rider_head': [-4, 0, 0], 'hammer': CARRY, 'left': REINS},
    },
    'Death': {
        'struck': {'frame': 6, 'barrel': [[0, -3, -6], [-5, 0, 0]], 'head': [-22, 0, 10], 'hooves': {}, 'hips': [[0, -1, 0], [2, 4, 0]], 'chest': [24, 10, 16], 'rider_head': [16, 4, 0], 'hammer': [[-30.5, 6.6, -7.2], [-1.26, -1.44, .31], [-2.25, -3.12, -1.34], [-2.94, 2.29, -1.21]], 'left': [[25, 20, 6], [1, -.3, -.4]]},
        'front collapses': {'frame': 17, 'barrel': [[2, 8, -16], [16, 6, 0]], 'head': [-6, 0, 12], 'tail': [-10, 0, 0], 'hooves': {'fore_r': [[-2, 16, 0], 0], 'fore_l': [[2, 14, 0], 0], 'hind_r': [[0, 2, 0], 0], 'hind_l': [[0, 2, 0], 0]}, 'hips': [[0, 2, 1], [8, 0, 0]], 'chest': [34, 8, 0], 'rider_head': [14, 0, 0], 'hammer': [[-21.4, 13.1, -30], [-1.1, 1.07, -.38], [-5.49, -1.17, 1.26], [-.34, -.52, -1.52]], 'left': REINS},
        'on its side': {'frame': 31, 'lying': True, 'barrel': [[30, 4, 0], [0, 96, 0]], 'boots': {'l': [-10, 12, 30]}, 'head': [6, 6, 0], 'tail': [10, 0, 0], 'hooves': {'fore_r': [[22, 12, 9], 35], 'fore_l': [[6, -10, 10], 60], 'hind_r': [[24, -18, 8], 45], 'hind_l': [[6, 8, 6], 20]}, 'hips': [[2, 0, 0], [6, 0, 0]], 'chest': [30, 26, 0], 'rider_head': [20, 18, 0],
                        'hammer': [[13.8, 31.4, -21.5], [-0.04, 0.79, -0.18], [-0.05, -1.0, 1.27], [0.33, -2.31, -3.28]], 'left': [[10, 26, 10], [0, .4, -1]]},
    },
}

# In-betweens for full motion: only the parts named here pass through these values.
BREAKS = {
    'Hit': {3: {'head': [-18, 0, 20], 'tail': [28, 0, 0]}},  # the boar flinches before the rider is thrown back
}




BREAKS['Chop'] = {
    8: {'hammer': [[-25.3, 4.9, 17.8], [-0.26, -0.78, 0.57], [-0.68, -0.73, -0.05], [-0.42, 0.78, 0.46]]},
    9: {'hammer': [[-25.8, 2.2, 21.4], [-0.27, -0.84, 0.46], [-0.65, -0.76, 0.0], [-0.41, 0.76, 0.51]]},
    12: {'hammer': [[-27.0, 2.9, 22.4], [-0.42, -0.72, 0.55], [-0.69, -0.52, 0.49], [-0.47, 0.85, 0.25]]},
    13: {'hammer': [[-26.0, 10.8, 9.9], [-0.52, -0.31, 0.8], [-0.75, -0.27, 0.6], [-0.66, 0.69, -0.28]]},
    14: {'hammer': [[-24.3, 18.4, -1.6], [-0.7, 0.09, 0.71], [-0.77, -0.12, 0.63], [-0.64, 0.5, -0.58]]},
    15: {'hammer': [[-22.9, 24.4, -10.7], [-0.72, 0.52, 0.46], [-0.74, -0.05, 0.67], [-0.47, 0.27, -0.84]]},
    18: {'hammer': [[-20.5, 25.2, -21.2], [-0.74, 0.67, -0.09], [-0.68, 0.12, 0.73], [-0.25, -0.15, -0.96]]},
}




BREAKS['Death'] = {
    10: {'hammer': [[-31.2, 8.2, -17.2], [-0.96, -0.23, 0.16], [-0.72, -0.67, -0.19], [-0.74, 0.28, -0.62]]},
    11: {'hammer': [[-29.8, 8.9, -20.3], [-0.99, 0.0, 0.15], [-0.81, -0.57, -0.15], [-0.69, 0.17, -0.71]]},
    13: {'hammer': [[-28.0, 9.6, -25.3], [-0.94, 0.33, -0.03], [-0.89, -0.45, -0.09], [-0.48, -0.01, -0.88]]},
    18: {'hammer': [[-19.9, 17.5, -29.8], [-0.69, 0.72, -0.05], [-0.96, -0.2, 0.19], [-0.23, -0.3, -0.93]]},
    19: {'hammer': [[-17.1, 20.5, -29.9], [-0.8, 0.58, 0.16], [-0.93, -0.33, 0.19], [-0.25, -0.19, -0.95]]},
    20: {'hammer': [[-15.5, 23.5, -29.6], [-0.72, 0.54, 0.44], [-0.87, -0.44, 0.21], [-0.4, 0.13, -0.9]]},
    21: {'hammer': [[-12.9, 26.1, -30.1], [-0.73, 0.48, 0.49], [-0.82, -0.56, 0.12], [-0.47, 0.2, -0.86]]},
    22: {'hammer': [[-8.8, 28.3, -29.9], [-0.65, 0.55, 0.52], [-0.86, -0.51, -0.01], [-0.47, 0.25, -0.85]]},
    23: {'hammer': [[-5.9, 29.4, -30.2], [-0.47, 0.61, 0.64], [-0.79, -0.59, 0.13], [-0.52, 0.19, -0.83]]},
    24: {'hammer': [[-3.0, 31.5, -29.6], [-0.29, 0.59, 0.75], [-0.7, -0.64, 0.33], [-0.46, 0.05, -0.89]]},
    27: {'hammer': [[5.6, 35.0, -27.2], [0.05, 0.54, 0.84], [-0.21, -0.56, 0.8], [-0.08, -0.5, -0.86]]},
    28: {'hammer': [[9.6, 36.4, -25.9], [-0.18, 0.63, 0.75], [-0.16, -0.62, 0.77], [0.09, -0.62, -0.78]]},
    29: {'hammer': [[13.0, 35.8, -21.9], [-0.34, 0.94, 0.09], [-0.11, -0.54, 0.83], [0.11, -0.56, -0.82]]},
    32: {'hammer': [[13.5, 31.7, -21.7], [-0.11, 0.97, -0.2], [-0.02, -0.63, 0.78], [0.12, -0.57, -0.82]]},
    36: {'hammer': [[13.5, 31.1, -22.5], [-0.01, 0.99, -0.14], [-0.04, -0.53, 0.85], [0.11, -0.61, -0.79]]},
    37: {'hammer': [[13.6, 31.1, -22.0], [-0.04, 0.99, -0.16], [-0.13, -0.63, 0.76], [0.13, -0.57, -0.81]]},
    41: {'hammer': [[14.2, 30.9, -21.5], [-0.09, 0.98, -0.18], [-0.07, -0.65, 0.75], [0.1, -0.48, -0.87]]},
}

if __name__ == '__main__':
    Path(__file__).with_name('keys.json').write_text(json.dumps(KEYS, indent=1) + '\n')

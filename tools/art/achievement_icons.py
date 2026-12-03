"""The achievements' icons: 16x16 pixel art, one per achievement (switch/achievement_icons.h is made from this file).

    python3 tools/art/achievement_icons.py header   writes switch/achievement_icons.h
    python3 tools/art/achievement_icons.py sheet OUT.png [scale]   every icon on one sheet, unlocked and locked

Each icon is up to 16 rows of 16 characters, one a pixel, from PALETTE ('.' clear); shorter icons are centred
vertically. They are drawn on the Switch's overlays (the debug menu's achievements list and the unlock notices) two
or three times their size, on a tile of their own. Nothing in them is the game's: no character, logo or art of it.
"""
import os
import sys

PALETTE = {
    '.': None,
    'k': (20, 20, 30),      # outline
    'm': (42, 42, 56),      # near black
    'd': (74, 78, 96),      # dark grey
    'g': (140, 146, 162),   # grey
    'l': (200, 206, 216),   # light grey
    'w': (248, 248, 248),   # white
    'r': (224, 58, 58),     # red
    'R': (150, 32, 32),     # dark red
    'o': (243, 154, 43),    # orange
    'y': (255, 216, 74),    # yellow, gold
    'Y': (201, 146, 22),    # dark gold
    'b': (74, 142, 240),    # blue
    'B': (35, 74, 156),     # dark blue
    'c': (127, 216, 255),   # cyan
    'n': (160, 106, 54),    # brown
    'N': (99, 64, 28),      # dark brown
    't': (242, 201, 142),   # tan
    'p': (255, 143, 191),   # pink
    'P': (200, 70, 126),    # dark pink
    'v': (160, 112, 224),   # violet
    'V': (94, 58, 154),     # dark violet
    'G': (76, 195, 90),     # green
    'e': (34, 120, 46),     # dark green
    'z': (196, 122, 64),    # bronze
    'Z': (126, 72, 30),     # dark bronze
}

# shapes used more than once, recoloured
MEDAL = [
    ".kkkk......kkkk.",
    ".kBbbk....krrRk.",
    "..kBbbk..krrRk..",
    "...kBbbkkrrRk...",
    "....kBbbrrRk....",
    ".....kkkkkk.....",
    "....kYYYYYYk....",
    "...kYyyyyyyYk...",
    "..kYyywyyyyyYk..",
    "..kYywyyyyyyYk..",
    "..kYyyyyyyyyYk..",
    "..kYyyyyyyyyYk..",
    "...kYyyyyyyYk...",
    "....kYYYYYYk....",
    ".....kkkkkk.....",
]
TROPHY = [
    "...kkkkkkkkkk...",
    ".kkkywyyyyyYkkk.",
    "kk.kywyyyyyYk.kk",
    "k..kyyyyyyyYk..k",
    "kk.kyyyyyyyYk.kk",
    ".kkkyyyyyyyYkkk.",
    "...kyyyyyyyYk...",
    "....kyyyyyYk....",
    ".....kyyyYk.....",
    "......kYYk......",
    "......kyYk......",
    ".....kkyYkk.....",
    "....kyyyyyYk....",
    "....kYYYYYYk....",
    "....kkkkkkkk....",
]
STAR = [
    ".......kk.......",
    "......kwyk......",
    "......kyyk......",
    ".....kyyyYk.....",
    "kkkkkkyyyYkkkkkk",
    "kwyyyyyyyyyyyYYk",
    ".kyyyyyyyyyyyYk.",
    "..kyyyyyyyyyYk..",
    "...kyyyyyyyYk...",
    "....kyyyyyYk....",
    "....kyyyyyYk....",
    "...kyyyyyyyYk...",
    "...kyyykkyyYYk..",
    "..kyyyk..kyyYk..",
    "..kyyk....kyYk..",
    "..kkk......kkk..",
]
HEART = [
    "..kkkk....kkkk..",
    ".krrrrk..krrrrk.",
    "krwrrrrkkrrrrrRk",
    "krwrrrrrrrrrrrRk",
    "krrrrrrrrrrrrrRk",
    "krrrrrrrrrrrrrRk",
    "krrrrrrrrrrrrrRk",
    ".krrrrrrrrrrrRk.",
    "..krrrrrrrrrRk..",
    "...krrrrrrrRk...",
    "....krrrrrRk....",
    ".....krrrRk.....",
    "......krRk......",
    ".......kk.......",
]


def recolour(rows, mapping):
    return [''.join(mapping.get(ch, ch) for ch in row) for row in rows]


SILVER = {'y': 'l', 'Y': 'g'}
BRONZE = {'y': 'z', 'Y': 'Z'}
PLATINUM = {'y': 'c', 'Y': 'b'}
PINK = {'r': 'p', 'R': 'P'}

# the achievements' ids, as src/game/achievements.cpp names them, in its order
ICONS = {
    'employee_of_the_month': [  # a slice of pizza
        ".kkkkkkkkkkkkkk.",
        "kNnnnnnnnnnnnnNk",
        "kNNNNNNNNNNNNNNk",
        ".kyyyyyyyyyyyyk.",
        ".kyrRyyyyyrRyyk.",
        "..kyyyyyyyyyyk..",
        "..kyyyrRyyyyyk..",
        "...kyyyyyyyyk...",
        "...kyrRyyyyyk...",
        "....kyyyyyyk....",
        "....kyyyrRyk....",
        ".....kyyyyk.....",
        "......kyyk......",
        ".......kk.......",
    ],
    'shutterbug': [  # a camera
        "....kkkkk.......",
        "...kgggggk......",
        ".kkkkkkkkkkkkkk.",
        "kgggggggggggwwgk",
        "kddddkkkkkkddddk",
        "kdddkbBBBBbkdddk",
        "klllkBcBBBBklllk",
        "klllkBBBBBBklllk",
        "kdddkbBBBBbkdddk",
        "kddddkkkkkkddddk",
        "kddddddddddddddk",
        ".kkkkkkkkkkkkkk.",
    ],
    'knowledge_seeker': [  # a light bulb
        "......kkkk......",
        "....kkyyyykk....",
        "...kyywyyyyyk...",
        "..kyywyyyyyyyk..",
        "..kywyyyyyyyyk..",
        "..kyyyyyyyyyyk..",
        "..kyyyyyyyyyyk..",
        "...kyyyyyyyyk...",
        "....kyyyyyyk....",
        ".....kyyyyk.....",
        ".....kllllk.....",
        ".....kggggk.....",
        ".....kllllk.....",
        ".....kggggk.....",
        "......kddk......",
        ".......kk.......",
    ],
    'silver_medalist': recolour(MEDAL, SILVER),
    'gold_medalist': MEDAL,
    'drenched_explorer': [  # a buoy on the water
        ".......kk.......",
        "......kyyk......",
        ".......kk.......",
        "......kddk......",
        ".....krrrrk.....",
        ".....krrrrk.....",
        "....kwwwwwwk....",
        "....kwwwwwwk....",
        "...krrrrrrrrk...",
        "...krrrrrrrrk...",
        "..kkkkkkkkkkkk..",
        "bbcbbbbbcbbbbcbb",
        "bBbbbcbbbBbbcbbb",
        "BBbBBBBbBBBbBBBb",
        "BBBBBBBBBBBBBBBB",
    ],
    'watchful_explorer': [  # an eye
        ".....kkkkkk.....",
        "...kkwwwwwwkk...",
        "..kwwwwbbwwwwk..",
        ".kwwwwbBBbwwwwk.",
        "kwwwwbBkwBbwwwwk",
        "kwwwwbBkkBbwwwwk",
        ".kwwwwbBBbwwwwk.",
        "..kwwwwbbwwwwk..",
        "...kkwwwwwwkk...",
        ".....kkkkkk.....",
    ],
    'towering_explorer': [  # a skyscraper
        ".......kk.......",
        ".......kk.......",
        "......kllk......",
        ".....kllllk.....",
        ".....kcdcdk.....",
        ".....kllllk.....",
        "....kllllllk....",
        "....kcdcdcdk....",
        "....kllllllk....",
        "....kdcdcdck....",
        "...kllllllllk...",
        "...kcdcdcdcdk...",
        "...kllllllllk...",
        "...kdcdcdcdck...",
        "...kllllllllk...",
        "..kkkkkkkkkkkk..",
    ],
    'vigilant_explorer': [  # a hideout's door
        ".....kkkkkk.....",
        "...kkNNNNNNkk...",
        "..kNNnnnnnnNNk..",
        "..kNnnnNNnnnNk..",
        ".kNnnnnNNnnnnNk.",
        ".kNnnnnNNnnnnNk.",
        ".kNnnnnNNnnnnNk.",
        ".kNnnnnNNnnyyNk.",
        ".kNnnnnNNnnyyNk.",
        ".kNnnnnNNnnnnNk.",
        ".kNnnnnNNnnnnNk.",
        ".kNnnnnNNnnnnNk.",
        ".kNnnnnNNnnnnNk.",
        ".kkkkkkkkkkkkkk.",
    ],
    'master_explorer': [  # a compass
        ".....kkkkkk.....",
        "...kkyyyyyykk...",
        "..kywwwrrwwwyk..",
        ".kywwwwrrwwwwyk.",
        ".kywwwrrrrwwwyk.",
        "kywwwwrrrrwwwwyk",
        "kywlwwrRRrwwlwyk",
        "kywwwwlddlwwwwyk",
        "kywwwwllllwwwwyk",
        ".kywwwllllwwwyk.",
        ".kywwwwllwwwwyk.",
        "..kywwwllwwwyk..",
        "...kkyyyyyykk...",
        ".....kkkkkk.....",
    ],
    'friend_to_children': [  # a balloon
        ".....kkkkk......",
        "....krrrrrk.....",
        "...krrwrrrrk....",
        "...krwrrrrrk....",
        "...krrrrrrRk....",
        "...krrrrrrRk....",
        "....krrrrRk.....",
        ".....krrRk......",
        "......kRk.......",
        ".......l........",
        "......l.........",
        ".......l........",
        "........l.......",
        ".......l........",
        "......l.........",
    ],
    'peace_maker': [  # a white flag
        "..kk............",
        "..kgkkkkkkkk....",
        "..kgkwwwwwwwk...",
        "..kgkwwwwwwwwk..",
        "..kgkwwwwwwwlwk.",
        "..kgkwwwwwwwlk..",
        "..kgkwwwwwwlk...",
        "..kgkkkkkkkk....",
        "..kgk...........",
        "..kgk...........",
        "..kgk...........",
        "..kgk...........",
        "..kgk...........",
        "..kgk...........",
        ".kkkkk..........",
    ],
    'bane_of_petty_thieves': [  # a handbag
        ".....kkkkkk.....",
        "....kk....kk....",
        "....k......k....",
        "..kkkkkkkkkkkk..",
        ".kVVVVVVVVVVVVk.",
        ".kVvvvvvvvvvvVk.",
        ".kVvvvyyyvvvvVk.",
        ".kVvvvyyyvvvvVk.",
        ".kVvvvvvvvvvvVk.",
        ".kVvvvvvvvvvvVk.",
        ".kVVVVVVVVVVVVk.",
        "..kkkkkkkkkkkk..",
    ],
    'thug_mugger': [  # a robber's mask
        ".kkkkk....kkkkk.",
        "kgddddkkkkddddgk",
        "kddddddddddddddk",
        "kddkwwkddkwwkddk",
        "kddkwwkddkwwkddk",
        "kdddkkddddkkdddk",
        ".kddddk..kddddk.",
        "..kkkk....kkkk..",
    ],
    'watch_dog': [  # a padlock
        ".....kkkkkk.....",
        "....kllllllk....",
        "...kllkkkkllk...",
        "...klk....klk...",
        "...klk....klk...",
        ".kkkkkkkkkkkkkk.",
        ".kyyyyyyyyyyyyk.",
        ".kyYYYYkkYYYYyk.",
        ".kyYYYkddkYYYyk.",
        ".kyYYYYkkYYYYyk.",
        ".kyYYYYkkYYYYyk.",
        ".kyyyyyyyyyyyyk.",
        ".kkkkkkkkkkkkkk.",
    ],
    'anger_manager': [  # a steering wheel
        ".....kkkkkk.....",
        "...kkggggggkk...",
        "..kggkkkkkkggk..",
        ".kgk........kgk.",
        ".kgk........kgk.",
        "kgk..........kgk",
        "kgkkkkkkkkkkkkgk",
        "kgddddkrrkddddgk",
        "kgkkkkkddkkkkkgk",
        ".kgk..kddk..kgk.",
        ".kgk..kddk..kgk.",
        "..kggkkddkkggk..",
        "...kkggggggkk...",
        ".....kkkkkk.....",
    ],
    'stick_up_artist': [  # a bag of money
        ".....kk..kk.....",
        "......kkkk......",
        "......kNNk......",
        ".....kttttk.....",
        "....kttttttk....",
        "...kttttttttk...",
        ".kttttyyyytttnk.",
        ".ktttyttttttttk.",
        ".kttttyyytttttk.",
        ".kttttttytytttk.",
        ".ktttyyyyttttnk.",
        ".kttttttttttnnk.",
        "..kttttttttnnk..",
        "...kkkkkkkkkk...",
    ],
    'party_crasher': [  # a party hat
        ".......yy.......",
        "......kyyk......",
        ".G....krrk......",
        ".....krrrrk...p.",
        ".....kyyyyk.....",
        "....krrrrrrk....",
        "....krbrrbrk..c.",
        "...kyyyyyyyyk...",
        ".p.krrrrrrrrk...",
        "..krrbrrrbrrrk..",
        "..kyyyyyyyyyyk.G",
        ".krrrrrrrrrrrrk.",
        ".kkkkkkkkkkkkkk.",
        "...c......p.....",
    ],
    'lifter_of_spirits': [  # a smile
        ".....kkkkkk.....",
        "...kkyyyyyykk...",
        "..kyyyyyyyyyyk..",
        ".kyyyyyyyyyyyyk.",
        ".kyyykyyyykyyyk.",
        "kyyyykyyyykyyyyk",
        "kyyyyyyyyyyyyyyk",
        "kyyyyyyyyyyyyyyk",
        "kyykyyyyyyyykyyk",
        ".kyykyyyyyykyyk.",
        ".kyyykkkkkkyyyk.",
        "..kyyyyyyyyyyk..",
        "...kkyyyyyykk...",
        ".....kkkkkk.....",
    ],
    'sucker': [  # a lollipop
        ".....kkkkkk.....",
        "....kppppppk....",
        "...kppwwwwppk...",
        "...kpwwrrwwpk...",
        "...kpwrpprwpk...",
        "...kpwrpprwpk...",
        "...kpwwrrwwpk...",
        "...kppwwwwppk...",
        "....kppppppk....",
        ".....kkkkkk.....",
        "......kwwk......",
        "......kwlk......",
        "......kwlk......",
        "......kwlk......",
        "......kkkk......",
    ],
    'automobile_avenger': [  # a car
        "....kkkkkkk.....",
        "...krrcccrrk....",
        "..krrccccrrrk...",
        ".kkrrrrrrrrrrkk.",
        "krrrrrrrrrrrrrrk",
        "kyrrrrrrrrrrrrRk",
        "kRRRRRRRRRRRRRRk",
        "kkkkkkkkkkkkkkkk",
        "..kddk....kddk..",
        "..kddk....kddk..",
        "...kk......kk...",
    ],
    'life_preserver': [  # a life ring
        ".....kkkkkk.....",
        "...kkoooowwkk...",
        "..kooooowwwwwk..",
        ".koooooowwwwwwk.",
        ".kooookkkkwwwwk.",
        "kooook....kwwwwk",
        "kooook....kwwwwk",
        "kwwwwk....kooook",
        "kwwwwk....kooook",
        ".kwwwwkkkkooook.",
        ".kwwwwwwooooook.",
        "..kwwwwwoooook..",
        "...kkwwwwookk...",
        ".....kkkkkk.....",
    ],
    'human_ambulance': [  # a heart with a plus
        "..kkkk....kkkk..",
        ".krrrrk..krrrrk.",
        "krprrrrkkrrrrrRk",
        "krrrrrrwwrrrrrRk",
        "krrrrrrwwrrrrrRk",
        "krrrwwwwwwwwrrRk",
        "krrrwwwwwwwwrrRk",
        ".krrrrrwwrrrrRk.",
        "..krrrrwwrrrRk..",
        "...krrrrrrrRk...",
        "....krrrrrRk....",
        ".....krrrRk.....",
        "......krRk......",
        ".......kk.......",
    ],
    'honorary_deputy': [  # a police shield
        ".kkkkkkkkkkkkkk.",
        ".kBbbbbbbbbbbBk.",
        ".kbbbbbyybbbbbk.",
        ".kbbbbbyybbbbbk.",
        ".kbbyyyyyyyybbk.",
        ".kbbbyyyyyybbbk.",
        ".kbbbbyyyybbbbk.",
        ".kbbbyybbyybbbk.",
        ".kbbbybbbbybbbk.",
        "..kbbbbbbbbbbk..",
        "...kbbbbbbbbk...",
        "....kbbbbbbk....",
        ".....kbbbbk.....",
        "......kbbk......",
        ".......kk.......",
    ],
    'crime_stopper': [  # handcuffs
        "..kkk......kkk..",
        ".klllk....klllk.",
        "klgkglkkkklgkglk",
        "klk.klkllklk.klk",
        "klgkglkkkklgkglk",
        ".klllk....klllk.",
        "..kkk......kkk..",
    ],
    'good_samaritan': [  # a helping plus
        ".....kkkkkk.....",
        "...kkGGGGGGkk...",
        "..kGGGGGGGGGGk..",
        ".kGGGGGwwGGGGGk.",
        ".kGGGGGwwGGGGGk.",
        "kGGGGGGwwGGGGGek",
        "kGGwwwwwwwwwwGek",
        "kGGwwwwwwwwwwGek",
        "kGGGGGGwwGGGGGek",
        ".kGGGGGwwGGGGek.",
        ".kGGGGGwwGGGGek.",
        "..kGGGGGGGGeek..",
        "...kkeeeeeekk...",
        ".....kkkkkk.....",
    ],
    'champ': recolour(TROPHY, SILVER),
    'mega_champ': TROPHY,
    'shock_absorber': [  # a lightning bolt
        "........kkkkkk..",
        ".......kwyyyyk..",
        "......kwyyyyk...",
        ".....kyyyyyk....",
        "....kyyyyyk.....",
        "...kyyyyyykkkk..",
        "..kyyyyyyyyyyk..",
        "..kkkkkyyyyyk...",
        "......kyyyyk....",
        ".....kyyyyk.....",
        ".....kyyyk......",
        "....kyyyk.......",
        "....kyyk........",
        "...kyyk.........",
        "...kyk..........",
        "...kk...........",
    ],
    'alien_buster': [  # a flying saucer
        "......kkkk......",
        ".....kcwcck.....",
        "....kcccccck....",
        "..kkkkkkkkkkkk..",
        ".kllllllllllllk.",
        "kllyllyllyllyllk",
        ".kggggggggggggk.",
        "..kkkkkkkkkkkk..",
        "......G..G......",
        ".....G....G.....",
        "....G......G....",
        "...G........G...",
    ],
    'big_game_hunter': [  # crosshairs
        ".....rrrrrr.....",
        "...rr..rr..rr...",
        "..r....rr....r..",
        ".r.....rr.....r.",
        ".r.....rr.....r.",
        "r..............r",
        "rrrrr..ww..rrrrr",
        "rrrrr..ww..rrrrr",
        "r..............r",
        ".r.....rr.....r.",
        ".r.....rr.....r.",
        "..r....rr....r..",
        "...rr..rr..rr...",
        ".....rrrrrr.....",
    ],
    'tentacle_wrangler': [  # a mechanical claw
        "............kkk.",
        "...........kllgk",
        "..........kllgk.",
        ".........kllgk..",
        "........kllgk...",
        ".......kllgk....",
        "......kllgk.....",
        ".....kllgk......",
        "....kllgk.......",
        "...kddddk.......",
        "..kddkkddk......",
        ".kddk..kddk.....",
        ".kdk....kdk.....",
        ".krk....krk.....",
    ],
    'speed_freak': [  # a speedometer
        ".....kkkkkk.....",
        "...kkddddddkk...",
        "..kdwddddddwdk..",
        ".kddddddddddrdk.",
        ".kwddddddddrdwk.",
        "kddddddddddrdddk",
        "kdddddddddrddddk",
        "kwdddddkrkddddwk",
        "kdddddkllkdddddk",
        "kkkkkkkkkkkkkkkk",
    ],
    'hardcore_gamer': [  # an arcade stick
        ".....kkkkkk.....",
        "....krrrrrrk....",
        "....krwrrrrk....",
        "....krrrrrRk....",
        ".....kkkkkk.....",
        "......kggk......",
        "......kggk......",
        "......kggk......",
        ".kkkkkkkkkkkkkk.",
        "kllllllllllllllk",
        "kddddddddddddddk",
        "kddyydddddbbdddk",
        "kddddddddddddddk",
        ".kkkkkkkkkkkkkk.",
    ],
    'hero_in_training': recolour(STAR, BRONZE),
    'hero': recolour(STAR, SILVER),
    'super_hero': STAR,
    'mega_hero': recolour(STAR, PLATINUM),
    'game_master': [  # a crown
        "..w....ww....w..",
        "..k....kk....k..",
        ".kyk..kyyk..kyk.",
        ".kyyk.kyyk.kyyk.",
        ".kyyykkyykkyyyk.",
        ".kyyyyyyyyyyyyk.",
        ".kyyryyybyyyryk.",
        ".kyyyyyyyyyyyyk.",
        ".kYYYYYYYYYYYYk.",
        ".kkkkkkkkkkkkkk.",
    ],
    'lover_not_a_fighter': recolour(HEART, PINK),

    'web_slinger': [  # a web
        "l......l......l.",
        ".l.....l.....l..",
        "..lllllllllll...",
        "..ll...l...ll...",
        "..l.l..l..l.l...",
        "..l..lllll..l...",
        "..l..ll.ll..l...",
        "lllllll.lllllll.",
        "..l..ll.ll..l...",
        "..l..lllll..l...",
        "..l.l..l..l.l...",
        "..ll...l...ll...",
        "..lllllllllll...",
        ".l.....l.....l..",
        "l......l......l.",
    ],
    'spring_loaded': [  # a spring
        "..kkkkkkkkkkkk..",
        "..kddddddddddk..",
        "..kkkkkkkkkkkk..",
        "...kllk.........",
        ".....kllk.......",
        ".......kllk.....",
        ".........kllk...",
        ".......kllk.....",
        ".....kllk.......",
        "...kllk.........",
        ".....kllk.......",
        ".......kllk.....",
        ".........kllk...",
        "..kkkkkkkkkkkk..",
        "..kddddddddddk..",
        "..kkkkkkkkkkkk..",
    ],
    'chain_reaction': [  # two links of a chain
        "...kkkkkk.......",
        "..kllllllk......",
        ".klkkkkkklk.....",
        ".klk....klk.....",
        ".klk..kkklkkkk..",
        ".klk.kllllllllk.",
        ".klkkklkkkkkkglk",
        "..kllllk....kglk",
        "...kkkkk....kglk",
        "......klk...kglk",
        "......kglkkkkglk",
        ".......kgggggggk",
        "........kkkkkkk.",
    ],
    'street_decorator': [  # a lamppost
        "......kkkk......",
        ".....kddddk.....",
        "....kddddddk....",
        "....kyyyyyyk....",
        ".....kyyyyk.....",
        "......kkkk......",
        ".......dk.......",
        ".......dk.......",
        ".......dk.......",
        ".......dk.......",
        ".......dk.......",
        ".......dk.......",
        "......kddk......",
        ".....kddddk.....",
        "....kkkkkkkk....",
    ],
    'hitchhiker': [  # a helicopter
        "kkkkkkkkkkkkkkk.",
        ".......kk.......",
        ".....kkkkkk.....",
        "...kkccbbbbbk...",
        "..kcccbbbbbbbkkk",
        "..kccbbbbbbbbbbk",
        "..kbbbbbbbbbbkkk",
        "...kkbbbbbbbk...",
        ".....kkkkkk.....",
        "....k......k....",
        "..kkkkkkkkkkkk..",
    ],
    'untouchable': [  # a bullet going by
        "................",
        "......kkkkkk....",
        "..l..kyyyYYYkk..",
        ".....kyyyYYYYYk.",
        "lll..kyyyYYYYYYk",
        ".....kYYYYYYYYk.",
        "..l..kYYYYYYkk..",
        "......kkkkkk....",
    ],
    'making_a_splash': [  # a splash
        "...c...c...c....",
        "....c..c..c.....",
        ".c..c.....c..c..",
        "..c..........c..",
        "......cbbc......",
        "....cbbBBbbc....",
        "..cbbBBBBBBbbc..",
        ".cbBBBBBBBBBBbc.",
        "bbbbbbbbbbbbbbbb",
        "BBbBBBBbBBBbBBBb",
        "BBBBBBBBBBBBBBBB",
    ],
    'excuse_me': [  # a speech bubble
        ".kkkkkkkkkkkkkk.",
        "kwwwwwwwwwwwwwwk",
        "kwwwwwwrrwwwwwwk",
        "kwwwwwwrrwwwwwwk",
        "kwwwwwwrrwwwwwwk",
        "kwwwwwwrrwwwwwwk",
        "kwwwwwwwwwwwwwwk",
        "kwwwwwwrrwwwwwwk",
        "kwwwwwwwwwwwwwwk",
        ".kkkkwwkkkkkkkk.",
        "....kwk.........",
        "....kk..........",
    ],
    'fast_delivery': [  # a pizza box on the move
        "....kkkkkkkkkkk.",
        "...ktttttttttnk.",
        "..ktttttttttnnk.",
        ".kkkkkkkkkkknnk.",
        ".kttttttttttknk.",
        ".kttrrrrrrttknk.",
        ".kttrrrrrrttkk..",
        ".kttttttttttk...",
        ".kkkkkkkkkkkk...",
        "................",
        "ll.lll..ll.lll..",
    ],
    'unstoppable': [  # a comic book bang
        ".......r........",
        "..r...rr...r....",
        "..rr..ryr.rr..r.",
        "...rryyyyrr..rr.",
        "....ryyyyyyrrr..",
        ".rrryyyyyyyyr...",
        "..ryyyykkyyyrrr.",
        "...ryyykkyyyyr..",
        "..rryyykkyyyr...",
        ".rrryyyyyyyyrr..",
        "....ryyykkyyrrr.",
        "...rrryykkyr....",
        "..rr..ryyyr.....",
        ".r....rr..rr....",
        "......r....r....",
    ],
    'halfway_there': [  # half a circle filled
        ".....kkkkkk.....",
        "...kkGGGdddkk...",
        "..kGGGGGdddddk..",
        ".kGGGGGGddddddk.",
        ".kGGGGGGddddddk.",
        "kGGGGGGGdddddddk",
        "kGGGGGGGdddddddk",
        "kGGGGGGGdddddddk",
        "kGGGGGGGdddddddk",
        ".kGGGGGGddddddk.",
        ".kGGGGGGddddddk.",
        "..kGGGGGdddddk..",
        "...kkGGGdddkk...",
        ".....kkkkkk.....",
    ],
    'every_last_corner': [  # a full circle, ticked
        ".....kkkkkk.....",
        "...kkGGGGGGkk...",
        "..kGGGGGGGGGGk..",
        ".kGGGGGGGGGGwGk.",
        ".kGGGGGGGGGwwGk.",
        "kGGGGGGGGGwwGGek",
        "kGGwGGGGGwwGGGek",
        "kGGwwGGGwwGGGGek",
        "kGGGwwGwwGGGGGek",
        ".kGGGwwwGGGGGek.",
        ".kGGGGwGGGGGGek.",
        "..kGGGGGGGGeek..",
        "...kkeeeeeekk...",
        ".....kkkkkk.....",
    ],
    'say_cheese': [  # a wedge of cheese
        "...........kk...",
        ".........kkyyk..",
        ".......kkyyyyk..",
        ".....kkyyyyyyk..",
        "...kkyyyyyyyyk..",
        ".kkyyyyyyyyyyk..",
        "kYYYYYYYYYYYYYk.",
        "kyyyYYyyyyyyyyk.",
        "kyyYkkYyyyYYyyk.",
        "kyyYkkYyyYkkYyk.",
        "kyyyYYyyyYkkYyk.",
        "kyyyyyyyyyYYyyk.",
        "kkkkkkkkkkkkkkk.",
    ],
    'art_director': [  # a painter's palette
        "....kkkkkkk.....",
        "..kkttttttttkk..",
        ".kttrrtttGGtttk.",
        "kttttrrttGGttttk",
        "ktbbttttttttyyk.",
        "ktbbtttttttyyk..",
        "ktttttttkkkkk...",
        "ktvvttttk.......",
        "kttvvttttk......",
        ".kttttwwttkk....",
        "..kktttwwtttk...",
        "....kkkkkkkk....",
    ],
}

ORDER = list(ICONS)


def grid(name):
    rows = ICONS[name]
    assert len(rows) <= 16, (name, len(rows))
    for r in rows:
        assert len(r) == 16, (name, r, len(r))
        for ch in r:
            assert ch in PALETTE, (name, ch)
    top = (16 - len(rows)) // 2
    return ['.' * 16] * top + rows + ['.' * 16] * (16 - len(rows) - top)


def write_header(path):
    keys = [k for k in PALETTE if k != '.']
    index = {k: i + 1 for i, k in enumerate(keys)}
    out = []
    out.append('#pragma once')
    out.append('// The achievements\' icons: 16x16 pixel art, a palette index a pixel (0 clear). Made by')
    out.append('// tools/art/achievement_icons.py from its drawings: change them there and run it again.')
    out.append('#include <cstdint>')
    out.append('')
    out.append('namespace sw::icons {')
    out.append('')
    out.append('// the palette, red in the low byte; [0] clear')
    cols = ['0x00000000u']
    for k in keys:
        r, g, b = PALETTE[k]
        cols.append('0xFF%02X%02X%02Xu' % (b, g, r))
    out.append('constexpr uint32_t kPalette[%d] = {' % len(cols))
    for i in range(0, len(cols), 8):
        out.append('    ' + ', '.join(cols[i:i + 8]) + ',')
    out.append('};')
    out.append('')
    out.append('struct Icon {')
    out.append('    const char* id;')
    out.append('    uint8_t px[256];')
    out.append('};')
    out.append('')
    out.append('constexpr Icon kIcons[] = {')
    for name in ORDER:
        g = grid(name)
        vals = [index[ch] if ch != '.' else 0 for row in g for ch in row]
        out.append('    {"%s", {' % name)
        for r in range(16):
            out.append('        ' + ','.join(str(v) for v in vals[r * 16:(r + 1) * 16]) + ',')
        out.append('    }},')
    out.append('};')
    out.append('')
    out.append('}  // namespace sw::icons')
    open(path, 'w').write('\n'.join(out) + '\n')


def render(name, scale, locked=False):
    from PIL import Image
    im = Image.new('RGBA', (16 * scale, 16 * scale), (0, 0, 0, 0))
    px = im.load()
    for y, row in enumerate(grid(name)):
        for x, ch in enumerate(row):
            c = PALETTE[ch]
            if c is None:
                continue
            if locked:
                l = int(0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2])
                l = int(l * 0.55 + 20)
                c = (l, l, l + 6)
            for dy in range(scale):
                for dx in range(scale):
                    px[x * scale + dx, y * scale + dy] = c + (255,)
    return im


def sheet(path, scale=3):
    from PIL import Image
    n = len(ORDER)
    cols = 9
    rows = (n + cols - 1) // cols
    cell = 16 * scale + 12
    im = Image.new('RGBA', (cols * cell * 2 + 20, rows * cell + 8), (40, 46, 70, 255))
    for i, name in enumerate(ORDER):
        x, y = (i % cols) * cell + 6, (i // cols) * cell + 6
        im.alpha_composite(render(name, scale), (x, y))
        im.alpha_composite(render(name, scale, True), (x + cols * cell + 20, y))
    im.convert('RGB').save(path)


if __name__ == '__main__':
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    if len(sys.argv) > 1 and sys.argv[1] == 'sheet':
        sheet(sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 3)
    else:
        for name in ORDER:
            grid(name)
        write_header(os.path.join(root, 'switch', 'achievement_icons.h'))
        print('%d icons' % len(ORDER))

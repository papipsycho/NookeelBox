# ============================================================================
# BOÎTE À MEUH CYLINDRIQUE v15 - FreeCAD 1.1
# ============================================================================
# MODIFS v15 par rapport a v14 :
#   1) Encoche d'acces SD au niveau du DFPlayer (le couvercle est trop epais
#      pour sortir la carte -> on ajoute une encoche pour l'attraper).
#   2) ESP32 : recul des pattes de 5mm + boursouflure cote vis et matiere
#      reduite sous le trou pour degager les composants soudes en bas.
#   --> Toutes ces modifs sont pilotees par des VARIABLES reglables (cherche "MODIF").
#
# ARCHITECTURE :
#   - Position normale : couvercle EN HAUT, fond au sol
#   - Pour faire "meuh" : retourner la boîte → SW-520D détecte → joue le son
#
# CONTENU :
#   - COUVERCLE : porte les PCB (ESP32, DFPlayer, SW-520D) à plat
#   - BOITIER BAS : batterie LiPo + haut-parleur collés au fond
# ============================================================================

import FreeCAD as App
import Part
from FreeCAD import Vector, Rotation, Placement
import math
import os

STEP_DIR = "C:\\Users\\julie\\Documents\\work\\Nokeelbox"
STEP_FILES = {
    "battery":  "lipo_603449_cell_only.step",
    "sw520d":   "sw520d_module__1_.step",
    "esp32":    "ESP32-C3_Supermini_Expansion_Board_v3__1_.step",
    "dfplayer": "DFPlayer_Mini_Assem_v1.step",
    "max98357": "MAX98357A_3W_I2S_AMP_v27.step",
    "microsd":  "microSD_breakout_mini.step",
    "speaker":  "Speaker_XHXDZ_20MM-8ohm1W-L60MM.step",
}

# ============================================================================
# PARAMÈTRES BOÎTIER
# ============================================================================
R_OUT = 50.0
BOX_H = 70.0       # hauteur du boitier
WALL  = 2.5
R_IN  = R_OUT - WALL

LID_OFFSET = 25    # vue éclatée. Mettre 0 pour fermer.

# ============================================================================
# ARCHI : CARTES SUR PLATEAU INTERNE (plus contre le couvercle)
# ============================================================================
MOUNT_ON_PLATEAU = True   # True = cartes sur plateau interne ; False = ancien (sous le couvercle)
PLATEAU_Z_TOP    = 32.0   # Z de la FACE SUPERIEURE du plateau (les cartes posent dessus)
PLATEAU_THK      = 2.5    # epaisseur du plateau
PLATEAU_GAP      = 6.0    # le plateau est PLUS PETIT que l'interieur de ce jeu (passage cables au pourtour)
PLATEAU_R        = R_IN - PLATEAU_GAP   # rayon du plateau
PLATEAU_HOLE_R   = 6.0    # trou central (passage cables) ; 0 = plateau plein
PLATEAU_COL_OD   = 6.0    # diametre des colonnes qui montent du fond
PLATEAU_COL_ANGLES = [45, 135, 225, 315]
PLATEAU_COL_R    = PLATEAU_R - PLATEAU_COL_OD/2 - 0.5   # rayon des colonnes (gardees sous le plateau)
PEG_INTO_BODY    = True   # True = les pieds du plateau s'emboitent dans des logements du fond (a coller)
PEG_DEPTH        = 1.5    # profondeur des logements dans le fond (borgne ; reste < WALL)
PEG_CLEAR        = 0.3    # jeu au rayon pour la colle (logement = colonne + ce jeu)
PLATEAU_PERF     = True   # True = grille de trous dans le plateau (pour serre-cables / Serflex)
PERF_DIA         = 2.5    # largeur des fentes (pont de matiere = PERF_PITCH - PERF_DIA)
PERF_PITCH       = 6.0    # entraxe des fentes (centre a centre ; + petit = plus de fentes)
PERF_MARGIN      = 5.0    # marge sans trous au bord du plateau
PERF_SLOTS       = True   # True = LIGNES de fentes (trous relies) ; False = trous ronds
# Fenetre de passage du SW-520D (il est haut ~40mm, accroche au couvercle, et traverse le plateau)
SW_PLATEAU_CLEAR = True   # True = decoupe une fenetre dans le plateau sous le SW-520D
SW_CLEAR_X       = 5.0    # centre de la fenetre (X) -> sous SW_POS
SW_CLEAR_Y       = -25.0  # centre de la fenetre (Y)
SW_CLEAR_SHAPE   = "rond" # "rond" = trou rond (SW_CLEAR_DIA) ; "rect" = fenetre (W x L)
SW_CLEAR_DIA     = 28.0   # diametre du trou rond
SW_CLEAR_W       = 16.0   # largeur de la fenetre rect (avant rotation)
SW_CLEAR_L       = 34.0   # longueur de la fenetre (avant rotation)
SW_CLEAR_ROT     = 0.0    # rotation de la fenetre (deg)
SW_CLEAR_COLLAR  = 2.0    # bord PLEIN autour de la fenetre SW : les fentes s'arretent
                          #   a cette distance du bord (0 = comme avant ; + = plus solide)
# Decalage VERTICAL applique a TOUS les holders + cartes pour les descendre du
# couvercle vers le plateau. C'est ton bouton global : monte/descends toute la
# pile de cartes d'un coup, puis affine chaque carte avec sa propre position Z.
MOUNT_DZ = -24.0 if MOUNT_ON_PLATEAU else 0.0

# ---- LAMELLES DE MAINTIEN (brident les cartes ; la moobox se retourne) ----
# Chaque lamelle = une barre qui couvre la carte sur toute sa LONGUEUR et se visse
# aux 2 BOUTS, dans un bossage de chaque cote de la carte.
LAM_USE        = False   # remplacees par des serre-cables dans la grille du plateau
LAM_W          = 8.0     # largeur de la barre
LAM_THK        = 2.5     # epaisseur de la barre
LAM_FOOT       = 4.0     # matiere ajoutee a chaque bout (autour de la vis), au-dela de la carte
LAM_SCREW_R    = 1.7     # rayon des 2 trous de vis DANS la lamelle (passant)
LAM_BOSS_OD    = 6.5     # diametre des 2 bossages dans le plateau
LAM_BOSS_PILOT = 1.2     # rayon des avant-trous (la vis s'auto-taraude dedans)
LAM_PRELOAD    = 0.3     # bossages un peu plus bas que la carte -> la barre appuie en serrant
# Liste des lamelles : ((x1,y1), (x2,y2), z_dessus_carte)
#   (x1,y1) et (x2,y2) = les 2 points de VIS, juste en DEHORS des 2 bords opposes de la carte
#   z_dessus_carte     = hauteur du DESSUS de la carte (a regler une fois la carte calee)
LAM_LIST = [
    ((-2.0, 17.0), (-2.0, 43.0), PLATEAU_Z_TOP + 2.0),   # barre le long du DFPlayer, vis aux 2 bouts
]

# ============================================================================
# COMPOSANTS COLLÉS AU FOND
# ============================================================================
BAT_H = 6.0
BAT_POS = Vector(0, 0, WALL + BAT_H/2)   # centree
BAT_ROT = Rotation(0, 0, 0)

SPK_T = 4.3
SPK_POS = Vector(0, 0, BOX_H - SPK_T)   # contre le couvercle, centre
SPK_ROT = Rotation(0, 0, 0)

# ============================================================================
# COMPOSANTS À PLAT SOUS LE COUVERCLE
# ============================================================================

# --- ESP32-C3 SuperMini ---
# >>> MODIF 2 : recul des pattes de 5mm <<<
# ESP_OFFSET decale a la fois le PCB, les trous et donc les plots+vis ensemble
# (ils restent alignes). Sens par defaut = -X (vers le centre).
# Si le recul doit etre dans l'autre sens, change ce vecteur, ex Vector(5,0,0)
# ou Vector(0,-5,0), etc.
ESP_OFFSET = Vector(0, 0, 0)

ESP_POS = Vector(6, -12, PLATEAU_Z_TOP + 2) + ESP_OFFSET    # pose a plat sur le plateau
ESP_ROT = Rotation()                                  # a plat (identite) ; ajuste si besoin
# Trous M2 calculés en monde (avec cette rotation) :
ESP_HOLE_1 = Vector(37.20, 4.70, 48.45) + ESP_OFFSET + Vector(0, 0, MOUNT_DZ)
ESP_HOLE_2 = Vector(37.20, -5.20, 48.45) + ESP_OFFSET + Vector(0, 0, MOUNT_DZ)

# --- DFPlayer Mini (porte la carte SD) ---
DF_HANG = 10.0
# >>> recul du "baton" DFPlayer / carte SD : decale plot + PCB + vis ensemble <<<
DF_OFFSET = Vector(0, -2, 0)   # ex: Vector(0, -3, 0) = recule de 3 mm en Y
DF_POS = Vector(-13, 13, PLATEAU_Z_TOP + 4) + DF_OFFSET     # pose a plat sur le plateau
DF_ROT = Rotation(Vector(1, 0, 0), -90)               # bascule le DFPlayer (et son holder) a plat
# --- NOUVELLES cartes : microSD breakout + MAX98357A (remplacent le DFPlayer) ---
# microSD : PCB deja a plat (origine au COIN du STEP : 18 x 20.5 x 3.5 mm)
SD_POS  = Vector(-24, 1.75, PLATEAU_Z_TOP + 0.1)   # coin du PCB (haut-gauche du plateau)
SD_ROT  = Rotation()                                  # deja a plat (regard -Z)
# MAX98357A (18 x 18 mm, pins qui depassent) : STEP debout -> Rx(-90) le couche
# a plat avec les pins vers le HAUT. Ajuste MAX_POS.z pour le poser pile.
MAX_POS = Vector(18, 12, PLATEAU_Z_TOP + 9)        # centre du PCB (haut-droite)
MAX_ROT = Rotation(Vector(1, 0, 0), 90)            # PCB a plat, pins vers le bas
DF_NOTCH_LOCAL = Vector(0, -3, -10.16)
DF_INSET = 4.2

# --- SW-520D ---
SW_POS = Vector(5, -25, 37)   # SW-520D reste attache au couvercle
SW_ROT = Rotation(Vector(0, 1, 0), -90)
SW_HOLE_LOCAL = Vector(7, 0, 0)

# --- Plot SW-520D (position INDEPENDANTE - ajustable librement) ---
SW_PLOT_X = 10           # position X du plot
SW_PLOT_Y = -25          # position Y du plot
SW_PLOT_Z_TOP = 44       # Z du HAUT du plot (ou la vis va arriver)
SW_PLOT_SIZE = 6.0       # cote du plot carre (affine pour economiser du filament)
SW_PLOT_OVERSHOOT = 5.0  # longueur de barre SOUS le trou (la barre s'arrete 5 mm apres le trou)

# ============================================================================
# OUVERTURES PAROI CYLINDRIQUE
# ============================================================================
SS_OPENING  = dict(angle=180, width=8.5, height=4.6, z=24)   # trou connecteur paroi : 8.5 large x 4.5 haut
# 2e bouton : meme taille, plus haut (regle 'z' pour la hauteur, 'angle' pour la position autour)
SS_OPENING2 = dict(angle=180, width=8.5, height=4.6, z=50)   # 2e bouton (12 mm au-dessus du 1er)
ADD_BTN2    = True    # True = perce le 2e bouton

# --- Connecteur USB-C DEPORTE monte sur le COUVERCLE (nouvelle archi) ---
# La SD reste dans le DFPlayer (on devisse le couvercle pour la changer) :
# plus de fente SD ni de cuvette. Le connecteur USB-C deporte traverse le
# couvercle et est relie a l'ESP32 par un cable a l'interieur.
# >>> AJUSTE CES COTES A TON CONNECTEUR <<<
USBC_POS_X     = 0.0     # position du centre du connecteur sur le couvercle (X)
USBC_POS_Y     = 30.0    # position du centre du connecteur sur le couvercle (Y)
USBC_ROT       = 0.0     # rotation du connecteur (deg)
# Connecteur reel : flasque 19 mm de large (oreilles comprises), face 4 mm de
# haut, corps 11 mm de profondeur. La face/oreilles posent SUR le couvercle,
# le corps descend dans la boite par le passage, 2 vis dans les oreilles.
USBC_HOLE_W    = 12.5    # PASSAGE du corps : largeur (sens des oreilles = 19 mm)
USBC_HOLE_L    = 4.5     # PASSAGE du corps : profondeur (face 4 mm + jeu)
USBC_SEAT      = True    # True = creuse un LOGEMENT pour la flasque (la met a fleur)
USBC_SEAT_W    = 19.6    # logement flasque : largeur (19 mm + jeu)
USBC_SEAT_L    = 6.5     # logement flasque : profondeur (oreilles + jeu)
USBC_SEAT_DEEP = 1.5     # logement : profondeur depuis le DESSUS (rester < WALL=2.5)
USBC_SCREWS    = False   # False = PAS de trous : on visse directement dans le couvercle
USBC_SCREW_SPACING = 16.0  # entraxe des 2 vis dans les oreilles (mm)
USBC_SCREW_R   = 1.5     # rayon des trous de vis (M2.5/M3 auto-taraud ~1.4-1.6)

# --- LED 5 mm sur le COUVERCLE ---
# La LED s'insere par le DESSOUS : son corps (5 mm) passe dans un logement large
# jusqu'a un epaulement, et sa tete ressort par le trou du dessus.
LED_ADD       = True    # True = perce l'emplacement LED
LED_POS_X     = -30.0   # position sur le couvercle (X)
LED_POS_Y     = 0.0     # position sur le couvercle (Y)
LED_DIA       = 5.0     # diametre nominal de la LED
LED_JEU       = 0.3     # jeu sur le diametre (trou = LED_DIA + LED_JEU)
LED_LIP       = 0.8     # epaulement : de combien le trou du DESSUS est plus etroit
                        #   (retient la LED ; 0 = trou droit traversant)
LED_SEAT_DEEP = 1.5     # profondeur du logement large depuis le DESSOUS (< WALL=2.5)

# ============================================================================
# LOGO (chauve-souris) grave sur le FOND de la boite du bas
# ============================================================================
ADD_LOGO      = False    # True = graver le logo sur le fond ; False = aucun logo
LOGO_W        = 60.0     # largeur du logo (mm)
LOGO_DEPTH    = 1.0      # profondeur de gravure (mm, rester < WALL=2.5)
LOGO_CX       = 0.0      # decalage du centre en X
LOGO_CY       = 0.0      # decalage du centre en Y
LOGO_ROT      = 0.0      # rotation du logo (deg)
LOGO_MIRROR_X = False    # True = miroir gauche/droite (lecture depuis l'autre face)

# ============================================================================
# COLONNES DU COUVERCLE
# ============================================================================
LID_BOSS_OD = 6
LID_BOSS_HOLE = 2.5
LID_BOSS_ANGLES = [45, 135, 225, 315]
LID_BOSS_RADIUS = R_IN - LID_BOSS_OD/2 + 0.3
# --- Fraisure des 4 trous du couvercle (tete de vis a fleur du DESSUS) ---
LID_CS          = True    # True = fraisure conique sur les 4 trous
LID_CS_HEAD_DIA = 5.5     # diametre de la fraisure en surface (tete de vis + jeu)
LID_CS_ANGLE    = 90      # angle inclus (90 = tete fraisee standard ; parois 45 -> imprimable)
LID_HOLE_R      = 1.7     # rayon du trou de passage de la vis

# ============================================================================
# HELPERS
# ============================================================================
def make_radial_box_cut(angle_deg, width, height, z, depth=None):
    if depth is None:
        depth = WALL + 4
    a = math.radians(angle_deg)
    box = Part.makeBox(depth, width, height,
                       Vector(-depth/2, -width/2, -height/2))
    r_center = R_IN + depth/2 - 1
    cx = r_center * math.cos(a)
    cy = r_center * math.sin(a)
    box.Placement = Placement(Vector(cx, cy, z),
                              Rotation(Vector(0, 0, 1), angle_deg))
    return box

def make_radial_round_cut(angle_deg, dia, z, depth=None):
    if depth is None:
        depth = WALL + 4
    a = math.radians(angle_deg)
    # cylindre d'axe radial (le long de +X avant rotation), centre sur la paroi
    cyl = Part.makeCylinder(dia/2.0, depth, Vector(-depth/2.0, 0, 0), Vector(1, 0, 0))
    r_center = R_IN + depth/2 - 1
    cx = r_center * math.cos(a)
    cy = r_center * math.sin(a)
    cyl.Placement = Placement(Vector(cx, cy, z),
                              Rotation(Vector(0, 0, 1), angle_deg))
    return cyl

def world_xy_from_pcb_local(pcb_pos, pcb_rot, lx, ly):
    """Transforme un point local du PCB en coordonnées monde XY."""
    p = pcb_rot.multVec(Vector(lx, ly, 0))
    return Vector(pcb_pos.x + p.x, pcb_pos.y + p.y, 0)

# ============================================================================
# CONSTRUCTION DU BOÎTIER
# ============================================================================
doc = App.newDocument("MooBox")

outer = Part.makeCylinder(R_OUT, BOX_H)
inner = Part.makeCylinder(R_IN, BOX_H - WALL + 1, Vector(0, 0, WALL))
body = outer.cut(inner)

# Colonnes du couvercle
boss_pts = []
for ang in LID_BOSS_ANGLES:
    a = math.radians(ang)
    boss_pts.append((LID_BOSS_RADIUS * math.cos(a),
                     LID_BOSS_RADIUS * math.sin(a)))
for x, y in boss_pts:
    boss = Part.makeCylinder(LID_BOSS_OD/2, BOX_H - 1, Vector(x, y, 0))
    body = body.fuse(boss)
    hole = Part.makeCylinder(LID_BOSS_HOLE/2, 8, Vector(x, y, BOX_H - 8))
    body = body.cut(hole)

# Découpes radiales (uniquement interrupteur)
body = body.cut(make_radial_box_cut(
    SS_OPENING['angle'], SS_OPENING['width'], SS_OPENING['height'], SS_OPENING['z']))
if ADD_BTN2:
    body = body.cut(make_radial_box_cut(
        SS_OPENING2['angle'], SS_OPENING2['width'], SS_OPENING2['height'], SS_OPENING2['z']))

# ============================================================================
# GRAVURE DU LOGO sur le fond exterieur (Z=0) de la boite du bas
# ============================================================================
# Silhouette stockee normalisee (largeur=1, centree, Y vers le haut).
import json as _json
_BAT_LOGO_JSON = r"""{"aspect":0.778935698797285,"polys":[{"ext":[[-0.4598,0.225],[-0.4448,0.21],[-0.4382,0.2132],[-0.4273,0.2068],[-0.4193,0.1982],[-0.4125,0.184],[-0.4107,0.1671],[-0.4121,0.1511],[-0.4217,0.1258],[-0.4217,0.1187],[-0.3386,0.1396],[-0.298,0.1451],[-0.2873,0.1442],[-0.3433,0.1302],[-0.3837,0.1172],[-0.5,0.0633],[-0.465,0.0195],[-0.4481,-0.0297],[-0.3827,-0.0627],[-0.3595,-0.1406],[-0.3153,-0.1445],[-0.3005,-0.1541],[-0.274,-0.1832],[-0.2471,-0.232],[-0.2491,-0.2231],[-0.2433,-0.2337],[-0.2376,-0.1663],[-0.2317,-0.1438],[-0.2424,-0.2249],[-0.2297,-0.2714],[-0.2095,-0.2063],[-0.1479,-0.2196],[-0.1644,-0.2454],[-0.1294,-0.2807],[-0.0748,-0.2985],[-0.0814,-0.3281],[-0.1123,-0.3412],[-0.0711,-0.3788],[-0.0646,-0.367],[-0.0615,-0.3522],[-0.0329,-0.3457],[-0.0178,-0.334],[0.0089,-0.3426],[0.0338,-0.3571],[0.0482,-0.3895],[0.0742,-0.3648],[0.0905,-0.3624],[0.1009,-0.335],[0.1079,-0.2922],[0.139,-0.2499],[0.1343,-0.2275],[0.18,-0.1993],[0.2315,-0.2498],[0.2462,-0.2193],[0.2982,-0.1634],[0.3606,-0.1756],[0.3677,-0.1237],[0.4046,-0.0565],[0.4791,-0.0423],[0.4736,0.0155],[0.5,0.0582],[0.4571,0.117],[0.444,0.2008],[0.4682,0.2349],[0.3913,0.2202],[0.3164,0.1911],[0.2428,0.169],[0.223,0.1672],[0.2089,0.0916],[0.178,0.0174],[0.2057,0.093],[0.2124,0.1526],[0.1925,0.0737],[0.1635,0.0533],[0.1637,0.0992],[0.1472,0.1468],[0.1654,0.2772],[0.1341,0.3529],[0.1231,0.3685],[0.1211,0.3775],[0.1264,0.3156],[0.1254,0.2762],[0.1136,0.2239],[0.104,0.2218],[0.0991,0.2276],[0.0976,0.2337],[0.1139,0.3064],[0.1162,0.3598],[0.1093,0.2954],[0.095,0.241],[0.0949,0.233],[0.098,0.2302],[0.0969,0.2263],[0.1011,0.2228],[0.0998,0.2193],[0.0714,0.2392],[0.0496,0.2404],[0.0349,0.2559],[0.0341,0.2608],[0.0184,0.2635],[-0.0069,0.2639],[-0.0334,0.26],[-0.0617,0.2496],[-0.0768,0.2366],[-0.0721,0.2424],[-0.0815,0.263],[-0.0903,0.2911],[-0.1041,0.3795],[-0.1063,0.3871],[-0.1103,0.3895],[-0.1163,0.3733],[-0.1159,0.3713],[-0.11,0.3876],[-0.1083,0.3823],[-0.1095,0.3849],[-0.1334,0.2209],[-0.1401,0.2433],[-0.1399,0.2776],[-0.1166,0.3718],[-0.1355,0.3143],[-0.1454,0.2736],[-0.1475,0.2512],[-0.1463,0.2287],[-0.1444,0.2179],[-0.1328,0.1872],[-0.15,0.1669],[-0.155,0.1519],[-0.1536,0.1446],[-0.1661,0.123],[-0.1722,0.1062],[-0.173,0.0927],[-0.1608,0.0882],[-0.1617,0.086],[-0.1694,0.0876],[-0.1732,0.0789],[-0.1651,0.077],[-0.1725,0.0647],[-0.1652,0.0482],[-0.1676,0.048],[-0.1734,0.0552],[-0.1987,0.1076],[-0.2047,0.1263],[-0.2054,0.1519],[-0.209,0.1664],[-0.2255,0.186],[-0.2428,0.1783],[-0.2294,0.1786],[-0.2249,0.1819],[-0.2225,0.1808],[-0.2159,0.1711],[-0.2148,0.1686],[-0.2173,0.1657],[-0.2219,0.1673],[-0.2241,0.1595],[-0.2273,0.1566],[-0.2229,0.168],[-0.2172,0.1665],[-0.2154,0.1697],[-0.2258,0.1691],[-0.2345,0.1424],[-0.2338,0.1364],[-0.2221,0.1193],[-0.195,0.0609],[-0.1917,0.05],[-0.194,0.0452],[-0.1997,0.053],[-0.2285,0.1209],[-0.2423,0.1444],[-0.2393,0.1576],[-0.2273,0.1791],[-0.2304,0.1781],[-0.2363,0.1697],[-0.2524,0.1637],[-0.3259,0.1966],[-0.4021,0.2211],[-0.4359,0.2284],[-0.4598,0.225]],"holes":[[[-0.1375,-0.2144],[-0.127,-0.2146],[-0.1133,-0.199],[-0.1118,-0.2045],[-0.108,-0.192],[-0.1053,-0.1997],[-0.0913,-0.2153],[-0.0994,-0.2448],[-0.1258,-0.2447],[-0.1375,-0.2144]],[[-0.0909,-0.0079],[-0.08,-0.0193],[-0.0866,0.0122],[-0.0931,0.0299],[-0.1005,0.0234],[-0.087,0.0552],[-0.0635,-0.0195],[-0.0449,-0.0986],[-0.0412,-0.0961],[-0.0401,-0.0975],[-0.0399,-0.0951],[-0.024,-0.0841],[0.0109,-0.1343],[0.0622,-0.0595],[0.0472,-0.1093],[0.044,-0.1317],[0.0306,-0.1555],[0.0316,-0.1587],[0.0359,-0.1596],[0.0159,-0.1741],[0.0021,-0.1876],[-0.0356,-0.1676],[-0.0431,-0.1333],[-0.0583,-0.0999],[-0.0724,-0.0615],[-0.0741,-0.0536],[-0.066,-0.0775],[-0.0738,-0.0414],[-0.076,-0.0355],[-0.0767,-0.0419],[-0.0784,-0.0342],[-0.0902,-0.0177],[-0.0889,-0.0163],[-0.0945,-0.0117],[-0.0909,-0.0079]],[[-0.1083,0.0785],[-0.109,0.0833],[-0.0878,0.0866],[-0.0588,0.0884],[-0.0644,0.095],[-0.0754,0.0982],[-0.0841,0.0971],[-0.1129,0.104],[-0.0794,0.1008],[-0.0893,0.1077],[-0.1093,0.1153],[-0.0972,0.1149],[-0.0941,0.1211],[-0.0979,0.1434],[-0.0929,0.1597],[-0.1004,0.1605],[-0.0935,0.1672],[-0.0878,0.1638],[-0.0838,0.1698],[-0.0743,0.1733],[-0.0686,0.1785],[-0.0674,0.1857],[-0.0597,0.1694],[-0.0933,0.1514],[-0.0829,0.1394],[-0.0914,0.1406],[-0.0832,0.1331],[-0.0855,0.1171],[-0.0808,0.1114],[-0.0731,0.1073],[-0.0622,0.1065],[-0.0636,0.1084],[-0.0591,0.1112],[-0.0544,0.1069],[-0.0586,0.1117],[-0.0567,0.1154],[-0.0608,0.1142],[-0.0716,0.1265],[-0.0623,0.1309],[-0.0577,0.136],[-0.0541,0.1356],[-0.0519,0.1213],[-0.0476,0.1225],[-0.0466,0.1171],[-0.0484,0.1156],[-0.0415,0.1104],[-0.0384,0.104],[-0.0394,0.0801],[-0.0273,0.0699],[-0.0591,0.0808],[-0.0641,0.0773],[-0.0571,0.0785],[0.0142,0.0546],[0.0825,0.0729],[0.0676,0.0472],[0.0499,0.0444],[0.043,0.0022],[0.0256,0.0449],[-0.002,0.0353],[-0.0293,0.0363],[-0.0416,0.0281],[-0.0528,0.0395],[-0.0733,0.0873],[-0.1187,0.065],[-0.1083,0.0785]]]}]}"""
if ADD_LOGO:
    try:
        _logo = _json.loads(_BAT_LOGO_JSON)
        _ca = math.cos(math.radians(LOGO_ROT)); _sa = math.sin(math.radians(LOGO_ROT))
        _mx = -1.0 if LOGO_MIRROR_X else 1.0

        def _logo_wire(pts):
            vs = []
            for x, y in pts:
                xx = x * _mx * LOGO_W
                yy = y * LOGO_W
                X = LOGO_CX + (xx * _ca - yy * _sa)
                Y = LOGO_CY + (xx * _sa + yy * _ca)
                v = Vector(X, Y, 0)
                if (not vs) or vs[-1].distanceToPoint(v) > 1e-4:
                    vs.append(v)
            if len(vs) < 3:                      # contour degenere -> ignore
                return None
            if vs[0].distanceToPoint(vs[-1]) > 1e-4:
                vs.append(vs[0])
            try:
                return Part.makePolygon(vs)
            except Exception:
                return None

        _solids = []
        for _poly in _logo["polys"]:
            _outer = _logo_wire(_poly["ext"])
            if _outer is None:
                continue
            _holes = []
            for _h in _poly.get("holes", []):
                _hw = _logo_wire(_h)
                if _hw is not None:
                    _holes.append(_hw)
            try:
                _face = Part.Face([_outer] + _holes)
            except Exception:
                _face = Part.Face(_outer)        # sans les trous si echec
            _solids.append(_face.extrude(Vector(0, 0, LOGO_DEPTH + 0.5)))
        if not _solids:
            raise Exception("aucun contour valide")
        _logo_solid = _solids[0]
        for _s in _solids[1:]:
            _logo_solid = _logo_solid.fuse(_s)
        # part sous Z=0 et remonte -> grave une cavite dans le fond (ouverture en Z=0)
        _logo_solid.Placement = Placement(Vector(0, 0, -0.5), Rotation())
        body = body.cut(_logo_solid)
        App.Console.PrintMessage("Logo grave sur le fond (largeur " + str(LOGO_W) + " mm).\n")
    except Exception as _e:
        App.Console.PrintWarning("Logo non grave : " + str(_e) + "\n")

# --- logements des pieds du plateau dans le fond (a remplir de colle) ---
if MOUNT_ON_PLATEAU and PEG_INTO_BODY:
    _pd = min(PEG_DEPTH, WALL - 0.4)
    for _ca in PLATEAU_COL_ANGLES:
        _px = PLATEAU_COL_R * math.cos(math.radians(_ca))
        _py = PLATEAU_COL_R * math.sin(math.radians(_ca))
        body = body.cut(Part.makeCylinder(PLATEAU_COL_OD/2.0 + PEG_CLEAR, _pd + 0.01,
                        Vector(_px, _py, WALL - _pd)))

# ============================================================================
# CUVETTE POUR LE LOGO (solide NATIF : loft entre 2 contours enroules -> fiable)
# ============================================================================
# Le badge est imprime a plat (1.5 mm) puis thermoforme et colle dans la cuvette.
LOGO_RECESS  = True
LOGO_ANGLE   = 0.0     # position autour de la boite (deg ; 0=+X, 90=+Y, 180=cote connecteur)
LOGO_Z       = 35.0    # hauteur du CENTRE du logo sur la paroi (mm)
RECESS_DEPTH = 1.6     # profondeur (badge 1.5mm + 0.1 -> legerement en retrait, plus sur)
RECESS_MARGIN= 0.8     # depassement au-dessus de la surface (coupe franche)
LOGO_MIRROR  = False   # True = miroir G/D si la cuvette sort inversee vs le badge
LOGO_XC      = 6.00    # centre X de la silhouette (nouveau logo v7)
LOGO_YC      = -17.70  # centre Y de la silhouette (nouveau logo v7)
LOGO_OUTLINE = [
        (-26.607, -13.389),
        (-24.341, -11.876),
        (-22.656, -7.791),
        (-22.691, -4.580),
        (-24.514, -3.115),
        (-24.511, -2.151),
        (-19.445, -2.514),
        (-12.780, -4.737),
        (-8.613, -0.492),
        (-3.296, 2.630),
        (-1.758, 7.219),
        (-1.173, 7.699),
        (-0.623, 7.288),
        (-0.071, 3.741),
        (7.385, 4.359),
        (12.569, 3.401),
        (12.858, 7.197),
        (13.605, 7.508),
        (16.123, 1.888),
        (20.477, -0.953),
        (24.175, -4.881),
        (31.764, -2.296),
        (36.519, -2.354),
        (36.919, -2.709),
        (36.945, -2.965),
        (36.900, -3.083),
        (36.879, -3.117),
        (36.861, -3.141),
        (36.852, -3.151),
        (36.842, -3.164),
        (34.365, -4.711),
        (34.298, -7.318),
        (36.334, -12.145),
        (38.608, -13.841),
        (36.913, -14.965),
        (36.275, -16.345),
        (36.400, -18.128),
        (37.523, -20.163),
        (33.776, -20.349),
        (31.379, -21.565),
        (29.723, -24.392),
        (29.184, -28.943),
        (26.789, -27.787),
        (23.940, -32.658),
        (19.935, -36.726),
        (16.754, -38.847),
        (12.870, -40.536),
        (12.056, -41.992),
        (11.410, -41.383),
        (10.242, -43.004),
        (8.569, -42.648),
        (8.558, -41.508),
        (2.484, -41.471),
        (2.717, -42.656),
        (1.863, -43.101),
        (-0.015, -41.237),
        (-0.137, -42.039),
        (-0.737, -42.146),
        (-2.117, -40.333),
        (-6.954, -37.944),
        (-9.727, -35.767),
        (-13.434, -31.494),
        (-15.835, -26.857),
        (-16.807, -27.245),
        (-17.296, -28.307),
        (-17.834, -28.251),
        (-17.338, -25.276),
        (-18.612, -22.086),
        (-21.328, -19.888),
        (-24.658, -19.753),
        (-24.305, -15.474),
    ]
if LOGO_RECESS:
    try:
        _msgn = -1.0 if LOGO_MIRROR else 1.0
        _ro = R_OUT + RECESS_MARGIN
        _ri = R_OUT - RECESS_DEPTH
        # 1) prisme silhouette ETENDU radialement (ses caps plats tombent HORS de la
        #    bande [_ri,_ro], donc n'influencent pas le fond)
        _rlo = _ri - 3.0; _rhi = _ro + 3.0
        _outer = []; _inner = []
        for (_lx, _ly) in LOGO_OUTLINE:
            _th = _msgn * (_lx - LOGO_XC) / R_OUT
            _h  = _ly - LOGO_YC
            _outer.append(Vector(_rhi*math.cos(_th), _rhi*math.sin(_th), _h))
            _inner.append(Vector(_rlo*math.cos(_th), _rlo*math.sin(_th), _h))
        _outer.append(_outer[0]); _inner.append(_inner[0])
        _prism = Part.makeLoft([Part.makePolygon(_inner), Part.makePolygon(_outer)], True)
        # 2) coquille cylindrique entre _ri et _ro -> impose un FOND CYLINDRIQUE
        #    (profondeur uniforme qui suit la courbure, au lieu d'une corde plate)
        _hh = 100.0
        _shell = Part.makeCylinder(_ro, _hh, Vector(0, 0, -_hh/2.0)).cut(
                 Part.makeCylinder(_ri, _hh + 2, Vector(0, 0, -_hh/2.0 - 1)))
        # 3) cuvette = intersection prisme ∩ coquille
        _cut = _prism.common(_shell)
        _cut.Placement = Placement(Vector(0, 0, LOGO_Z), Rotation(Vector(0, 0, 1), LOGO_ANGLE))
        body = body.cut(_cut)
        App.Console.PrintMessage("Cuvette logo creusee (fond cylindrique ; angle %s, Z %s).\n" % (LOGO_ANGLE, LOGO_Z))
    except Exception as _e:
        App.Console.PrintWarning("Cuvette logo echec : " + str(_e) + "\n")

body_obj = doc.addObject("Part::Feature", "01_Box_Body")
body_obj.Shape = body
body_obj.ViewObject.ShapeColor = (0.85, 0.85, 0.9)

# ============================================================================
# COUVERCLE avec colonnes pour PCB
# ============================================================================
lid_plate = Part.makeCylinder(R_OUT, WALL, Vector(0, 0, BOX_H))

# Trous de vis pour fixer le couvercle (+ fraisure sur le dessus)
for x, y in boss_pts:
    h = Part.makeCylinder(LID_HOLE_R, WALL + 1, Vector(x, y, BOX_H - 0.5))
    lid_plate = lid_plate.cut(h)
    if LID_CS:
        _csd = (LID_CS_HEAD_DIA/2.0 - LID_HOLE_R) / math.tan(math.radians(LID_CS_ANGLE/2.0))
        # cone large en surface (dessus = BOX_H + WALL), retreci vers le trou
        _cs = Part.makeCone(LID_CS_HEAD_DIA/2.0, LID_HOLE_R, _csd,
                            Vector(x, y, BOX_H + WALL), Vector(0, 0, -1))
        lid_plate = lid_plate.cut(_cs)

# Lèvre de centrage
lip = Part.makeCylinder(R_IN - 0.2, 1.5, Vector(0, 0, BOX_H - 1.5))
for x, y in boss_pts:
    clr = Part.makeCylinder(LID_BOSS_OD/2 + 0.3, 5, Vector(x, y, BOX_H - 3))
    lip = lip.cut(clr)
lid_plate = lid_plate.fuse(lip)

# --- Connecteur USB-C DEPORTE (traverse le couvercle) ---
# Construit centre sur l'origine en XY, puis oriente (USBC_ROT) et place (USBC_POS_*).
_usbc_tools = []
# passage de la prise (traversant)
_usbc_tools.append(Part.makeBox(USBC_HOLE_W, USBC_HOLE_L, WALL + 10,
                   Vector(-USBC_HOLE_W/2.0, -USBC_HOLE_L/2.0, BOX_H - 5)))
# logement / fraisure pour la collerette, creuse depuis le DESSUS du couvercle
if USBC_SEAT:
    _usbc_zf = BOX_H + WALL - USBC_SEAT_DEEP
    _usbc_tools.append(Part.makeBox(USBC_SEAT_W, USBC_SEAT_L, USBC_SEAT_DEEP + 1,
                       Vector(-USBC_SEAT_W/2.0, -USBC_SEAT_L/2.0, _usbc_zf)))
# 2 trous de vis de fixation
if USBC_SCREWS:
    for _sgn in (-1.0, 1.0):
        _usbc_tools.append(Part.makeCylinder(USBC_SCREW_R, WALL + 10,
                           Vector(_sgn*USBC_SCREW_SPACING/2.0, 0, BOX_H - 5)))
_usbc = _usbc_tools[0]
for _t in _usbc_tools[1:]:
    _usbc = _usbc.fuse(_t)
_usbc.Placement = Placement(Vector(USBC_POS_X, USBC_POS_Y, 0),
                            Rotation(Vector(0, 0, 1), USBC_ROT))
lid_plate = lid_plate.cut(_usbc)

# --- Emplacement LED 5 mm dans le couvercle ---
if LED_ADD:
    _ledr = (LED_DIA + LED_JEU) / 2.0
    # trou traversant (la tete de la LED sort par le dessus), retreci par l'epaulement
    _lt = Part.makeCylinder(max(0.5, _ledr - LED_LIP), WALL + 10,
                            Vector(LED_POS_X, LED_POS_Y, BOX_H - 5))
    lid_plate = lid_plate.cut(_lt)
    # logement large creuse par le DESSOUS -> l'epaulement retient le corps de la LED
    _ls = Part.makeCylinder(_ledr, LED_SEAT_DEEP + 1,
                            Vector(LED_POS_X, LED_POS_Y, BOX_H - 1))
    lid_plate = lid_plate.cut(_ls)
    App.Console.PrintMessage("Emplacement LED 5mm perce (X %s, Y %s).\n" % (LED_POS_X, LED_POS_Y))

# --- Trous de son dans le couvercle (sous le haut-parleur OVALE 25 x 35) ---
SPK_W     = 25.0   # largeur du HP ovale (X)
SPK_L     = 35.0   # longueur du HP ovale (Y)  (echange W/L pour tourner l'ovale)
SH_ANGLE  = 0.0    # rotation de l'ovale des trous (deg)
SH_R      = 1.0    # rayon des trous de son
SH_PITCH  = 3.5    # entraxe de la grille de trous
SH_MARGIN = 4.0    # retrait des trous par rapport au bord de l'ovale
spk_cx, spk_cy = SPK_POS.x, SPK_POS.y
_shax = (SPK_W - SH_MARGIN) / 2.0      # demi-axes de l'ellipse couverte par les trous
_shay = (SPK_L - SH_MARGIN) / 2.0
_shca = math.cos(math.radians(SH_ANGLE)); _shsa = math.sin(math.radians(SH_ANGLE))
sound_pts = []
_snx = int(_shax // SH_PITCH); _sny = int(_shay // SH_PITCH)
for _si in range(-_snx, _snx + 1):
    for _sj in range(-_sny, _sny + 1):
        _sx = _si * SH_PITCH; _sy = _sj * SH_PITCH
        if (_sx/_shax)**2 + (_sy/_shay)**2 <= 1.0:   # garde seulement dans l'ellipse
            _rx = _sx*_shca - _sy*_shsa               # tourne l'ovale
            _ry = _sx*_shsa + _sy*_shca
            sound_pts.append((spk_cx + _rx, spk_cy + _ry))
for hx, hy in sound_pts:
    h = Part.makeCylinder(SH_R, WALL + 10, Vector(hx, hy, BOX_H - 5))
    lid_plate = lid_plate.cut(h)

# Constantes colonnes
SO_OD = 5.0
M2_R = 0.85
M25_R = 1.05
M3_R = 1.25

# ============================================================================
# PLATEAU INTERNE (porte les cartes ; colonnes depuis le fond)
# ============================================================================
plateau = None
if MOUNT_ON_PLATEAU:
    plateau = Part.makeCylinder(PLATEAU_R, PLATEAU_THK,
                                Vector(0, 0, PLATEAU_Z_TOP - PLATEAU_THK))
    if PLATEAU_HOLE_R > 0:
        plateau = plateau.cut(Part.makeCylinder(PLATEAU_HOLE_R, PLATEAU_THK + 1,
                              Vector(0, 0, PLATEAU_Z_TOP - PLATEAU_THK - 0.5)))
    # --- ajourage du plateau : lignes de fentes (ou trous) pour serre-cables ---
    if PLATEAU_PERF:
        _ptools = []
        _z0 = PLATEAU_Z_TOP - PLATEAU_THK - 1
        _zh = PLATEAU_THK + 2
        _re  = (PLATEAU_R - PERF_MARGIN) - PERF_DIA/2.0       # rayon utile (bouts arrondis inclus)
        _rci = (PLATEAU_HOLE_R + PERF_DIA/2.0 + 2.0) if PLATEAU_HOLE_R > 0 else 0.0
        _pn = int(_re // PERF_PITCH) + 1
        def _slot(_x0, _x1, _y):
            if _x1 - _x0 < 0.1:
                return None
            _s = Part.makeBox(_x1 - _x0, PERF_DIA, _zh, Vector(_x0, _y - PERF_DIA/2.0, _z0))
            _s = _s.fuse(Part.makeCylinder(PERF_DIA/2.0, _zh, Vector(_x0, _y, _z0)))
            _s = _s.fuse(Part.makeCylinder(PERF_DIA/2.0, _zh, Vector(_x1, _y, _z0)))
            return _s
        for _pj in range(-_pn, _pn + 1):
            _y = _pj * PERF_PITCH
            if abs(_y) >= _re:
                continue
            _xspan = math.sqrt(_re*_re - _y*_y)
            if PERF_SLOTS:
                # une LIGNE de fente par rangee, fendue autour du trou central
                if _rci > 0 and abs(_y) < _rci:
                    _xc = math.sqrt(max(0.0, _rci*_rci - _y*_y))
                    for _seg in ((-_xspan, -_xc), (_xc, _xspan)):
                        _t = _slot(_seg[0], _seg[1], _y)
                        if _t is not None:
                            _ptools.append(_t)
                else:
                    _t = _slot(-_xspan, _xspan, _y)
                    if _t is not None:
                        _ptools.append(_t)
            else:
                # trous ronds individuels
                _ni = int(_xspan // PERF_PITCH)
                for _pi in range(-_ni, _ni + 1):
                    _x = _pi * PERF_PITCH
                    if _rci == 0 or _rci <= math.hypot(_x, _y) <= _re:
                        _ptools.append(Part.makeCylinder(PERF_DIA/2.0, _zh, Vector(_x, _y, _z0)))
        if _ptools:
            _slotscomp = Part.makeCompound(_ptools)
            # laisse un bord plein autour de la fenetre SW (renfort) : les fentes
            # ne mordent pas dans ce disque -> languettes voisines plus solides
            if SW_PLATEAU_CLEAR and SW_CLEAR_COLLAR > 0:
                _ko = Part.makeCylinder(SW_CLEAR_DIA/2.0 + SW_CLEAR_COLLAR, _zh + 2,
                                        Vector(SW_CLEAR_X, SW_CLEAR_Y, _z0 - 1))
                _slotscomp = _slotscomp.cut(_ko)
            plateau = plateau.cut(_slotscomp)
    # fenetre de passage du SW-520D a travers le plateau
    if SW_PLATEAU_CLEAR:
        if SW_CLEAR_SHAPE == "rond":
            _swc = Part.makeCylinder(SW_CLEAR_DIA/2.0, PLATEAU_THK + 2,
                                     Vector(0, 0, PLATEAU_Z_TOP - PLATEAU_THK - 1))
        else:
            _swc = Part.makeBox(SW_CLEAR_W, SW_CLEAR_L, PLATEAU_THK + 2,
                                Vector(-SW_CLEAR_W/2.0, -SW_CLEAR_L/2.0, PLATEAU_Z_TOP - PLATEAU_THK - 1))
        _swc.Placement = Placement(Vector(SW_CLEAR_X, SW_CLEAR_Y, 0),
                                   Rotation(Vector(0, 0, 1), SW_CLEAR_ROT))
        plateau = plateau.cut(_swc)
    for _ca in PLATEAU_COL_ANGLES:
        _cx = PLATEAU_COL_R * math.cos(math.radians(_ca))
        _cy = PLATEAU_COL_R * math.sin(math.radians(_ca))
        _colz0 = (WALL - min(PEG_DEPTH, WALL - 0.4)) if PEG_INTO_BODY else WALL
        plateau = plateau.fuse(Part.makeCylinder(PLATEAU_COL_OD/2.0,
                               PLATEAU_Z_TOP - _colz0, Vector(_cx, _cy, _colz0)))

# cible de fixation des holders : le plateau (nouvelle archi) ou le couvercle (ancien)
mount_tgt = plateau if (MOUNT_ON_PLATEAU and plateau is not None) else lid_plate

# ============================================================================
# FIXATION ESP32 : BERCEAU + LANGUETTE (pas de vis dans les trous du PCB)
# ============================================================================
# Le PCB est saisi par ses 2 bords longs (haut et bas) dans 2 rainures -> il ne
# peut pas tomber, meme boite retournee. Une butee bloque le coulissement et une
# languette retient a l'insertion.
# !!! POSITIONNE le berceau via ESP_PCB_* en regardant le PCB dans FreeCAD !!!
ESP_USE_CRADLE = False     # True = berceau ; False = ancien systeme a vis
ESP_USE_SCREWPLOTS = False # True = anciens plots a vis ; False = AUCUN support ESP
PCB_THICK      = 1.6       # epaisseur du PCB
PCB_JEU        = 0.3       # jeu sur l'epaisseur (fente = PCB_THICK + PCB_JEU)
ESP_PCB_FACE_X = 39.20     # X du plan du PCB (la ou sont les trous)        <-- AJUSTER
ESP_PCB_Y_C    = -0.25     # Y du centre du PCB (sa longueur est selon Y)   <-- AJUSTER
ESP_PCB_TOP_Z  = 50.0      # Z du bord SUPERIEUR du PCB                     <-- AJUSTER
ESP_PCB_HEIGHT = 22.53     # hauteur du PCB (selon Z)
ESP_RAIL_GRIP  = 1.5       # engagement du bord dans chaque rainure (<= bord libre 1-2mm)
ESP_RAIL_WALL  = 1.5       # epaisseur des parois des rails (en X)
ESP_RAIL_LEN   = 30.0      # longueur des rails (selon Y)
ESP_RAIL_CEIL  = 2.0       # epaisseur plafond/plancher des rails
ESP_STOP_END   = 1         # 1 = butee cote +Y, -1 = cote -Y (on insere par l'autre bout)
ESP_TAB_PROTR  = 0.5       # saillie de la languette de retenue (mm)
ESP_TAB_LEN    = 6.0       # longueur de la languette (mm)

# ============================================================================
# Option HOLDER : clip imprimable importe (STL Thingiverse) -- PRIORITAIRE
# ============================================================================
# Met le STL ESP32_C3_HOLDER_v4.stl dans STEP_DIR. Le bac est importe, oriente,
# place, puis (par defaut) SOUDE au couvercle -> une seule piece a imprimer.
# Le PCB se clipse ensuite dedans (plus besoin des trous ni de vis).
ESP_USE_HOLDER  = False                         # True = holder STL ; False = pas de holder STL
ESP_HOLDER_STL  = "ESP32_C3_HOLDER_v4.stl"      # a placer dans STEP_DIR
ESP_HOLDER_POS  = Vector(35, 1, BOX_H - 16.4) + Vector(0, 0, MOUNT_DZ)    # position du holder           <-- AJUSTER
# Rotation du bac autour de SON PROPRE CENTRE : 3 angles independants (deg).
# Change celui qui correspond a l'axe ou tu veux le faire tourner :
ESP_HOLDER_RX   = 90    # bascule avant / arriere (autour de X)
ESP_HOLDER_RY   = 0     # bascule gauche / droite (autour de Y)
ESP_HOLDER_RZ   = 270   # pivote a plat / vise l'USB-C (autour de Z, vertical)
ESP_HOLDER_FUSE = True  # True = soude au couvercle ; False = piece separee
# --- Degagement pour les SOUDURES du PCB (poche percee dans le bac) ---
# Le trou suit le bac (repere local) : LX/LY le deplacent SUR le bac.
ESP_SOLDER_CUT = True   # True = perce le degagement
ESP_SOLDER_LX  = 0.0    # position du trou sur le bac (sens largeur)   <-- AJUSTER
ESP_SOLDER_LY  = 7.6    # position du trou sur le bac (sens longueur)  <-- AJUSTER
ESP_SOLDER_W   = 20.0   # largeur du trou (mm)
ESP_SOLDER_L   = 6.0    # longueur du trou (mm)

if ESP_USE_HOLDER:
    try:
        import Mesh
        _hp = os.path.join(STEP_DIR, ESP_HOLDER_STL)
        if not os.path.exists(_hp):
            App.Console.PrintWarning("Holder STL introuvable : " + _hp + "\n")
        else:
            _hm = Mesh.Mesh(_hp)
            _hs = Part.Shape()
            _hs.makeShapeFromMesh(_hm.Topology, 0.05)
            _hs = _hs.removeSplitter()
            try:
                _hsolid = Part.makeSolid(_hs)
            except Exception:
                _hsolid = _hs
            _hcenter = _hsolid.BoundBox.Center   # centre du bac -> il pivote sur place
            _hrot = (Rotation(Vector(0, 0, 1), ESP_HOLDER_RZ)
                     .multiply(Rotation(Vector(0, 1, 0), ESP_HOLDER_RY))
                     .multiply(Rotation(Vector(1, 0, 0), ESP_HOLDER_RX)))
            _hsolid.Placement = Placement(ESP_HOLDER_POS, _hrot, _hcenter)
            if ESP_HOLDER_FUSE:
                try:
                    mount_tgt = mount_tgt.fuse(_hsolid)
                    App.Console.PrintMessage("Holder ESP32 soude au couvercle.\n")
                except Exception as _e2:
                    _hobj = doc.addObject("Part::Feature", "08_ESP32_Holder")
                    _hobj.Shape = _hsolid
                    App.Console.PrintWarning("Fusion holder echouee, ajoute en piece separee : " + str(_e2) + "\n")
            else:
                _hobj = doc.addObject("Part::Feature", "08_ESP32_Holder")
                _hobj.Shape = _hsolid
                _hobj.ViewObject.ShapeColor = (0.3, 0.6, 0.9)
                App.Console.PrintMessage("Holder ESP32 importe (piece separee).\n")

            if ESP_SOLDER_CUT:
                # poche dans le repere local du bac, puis MEME placement que le bac
                _sc = Part.makeBox(ESP_SOLDER_W, ESP_SOLDER_L, 14,
                                   Vector(ESP_SOLDER_LX - ESP_SOLDER_W/2,
                                          ESP_SOLDER_LY - ESP_SOLDER_L/2, -4))
                _sc.Placement = Placement(ESP_HOLDER_POS, _hrot, _hcenter)
                if ESP_HOLDER_FUSE:
                    mount_tgt = mount_tgt.cut(_sc)
                elif "_hobj" in dir():
                    _hobj.Shape = _hobj.Shape.cut(_sc)
                App.Console.PrintMessage("Degagement soudures perce.\n")
    except Exception as _e:
        App.Console.PrintWarning("Holder ESP32 echec : " + str(_e) + "\n")
elif ESP_USE_CRADLE:
    try:
        _sh = (PCB_THICK + PCB_JEU) / 2.0      # demi-fente (X)
        _oh = _sh + ESP_RAIL_WALL              # demi-largeur exterieure rail (X)
        _xf = ESP_PCB_FACE_X
        _y0 = ESP_PCB_Y_C - ESP_RAIL_LEN / 2.0
        _topz = ESP_PCB_TOP_Z
        _botz = ESP_PCB_TOP_Z - ESP_PCB_HEIGHT

        # Rail du HAUT : saisit le bord superieur, fente ouverte vers le bas
        _rt = Part.makeBox(2*_oh, ESP_RAIL_LEN, ESP_RAIL_GRIP + ESP_RAIL_CEIL,
                           Vector(_xf - _oh, _y0, _topz - ESP_RAIL_GRIP))
        _slot_t = Part.makeBox(2*_sh, ESP_RAIL_LEN + 2, ESP_RAIL_GRIP + 1,
                               Vector(_xf - _sh, _y0 - 1, _topz - ESP_RAIL_GRIP - 1))
        mount_tgt = mount_tgt.fuse(_rt.cut(_slot_t))

        # Rail du BAS : saisit le bord inferieur, fente ouverte vers le haut
        _rb = Part.makeBox(2*_oh, ESP_RAIL_LEN, ESP_RAIL_GRIP + ESP_RAIL_CEIL,
                           Vector(_xf - _oh, _y0, _botz - ESP_RAIL_CEIL))
        _slot_b = Part.makeBox(2*_sh, ESP_RAIL_LEN + 2, ESP_RAIL_GRIP + 1,
                               Vector(_xf - _sh, _y0 - 1, _botz))
        mount_tgt = mount_tgt.fuse(_rb.cut(_slot_b))

        # 2 montants arriere (+X, cote sans composants) reliant le bas au couvercle
        for _yy in (_y0 + 2.0, _y0 + ESP_RAIL_LEN - 6.0):
            _post = Part.makeBox(ESP_RAIL_WALL, 4.0, BOX_H - _botz,
                                 Vector(_xf + _sh, _yy, _botz))
            mount_tgt = mount_tgt.fuse(_post)

        # Butee de fin de course (bloque le coulissement selon Y)
        _ystop = (_y0 + ESP_RAIL_LEN - 1.5) if ESP_STOP_END > 0 else _y0
        _stop = Part.makeBox(2*_oh, 1.5, _topz - _botz,
                             Vector(_xf - _oh, _ystop, _botz))
        mount_tgt = mount_tgt.fuse(_stop)

        # Languette de retenue a l'extremite d'INSERTION (petit bossage a franchir)
        _yins = (_y0 + 0.5) if ESP_STOP_END > 0 else (_y0 + ESP_RAIL_LEN - 0.5 - ESP_TAB_LEN)
        _tab = Part.makeBox(ESP_TAB_PROTR, ESP_TAB_LEN, ESP_RAIL_GRIP,
                            Vector(_xf + _sh - ESP_TAB_PROTR, _yins, _topz - ESP_RAIL_GRIP))
        mount_tgt = mount_tgt.fuse(_tab)

        App.Console.PrintMessage("Berceau ESP32 cree (a positionner via ESP_PCB_*).\n")
    except Exception as _e:
        App.Console.PrintWarning("Berceau ESP32 echec : " + str(_e) + "\n")
elif ESP_USE_SCREWPLOTS:
    # ----- ANCIEN systeme a vis (plots + boursouflure) -----
    ESP_PLOT_SIZE  = 4.5
    ESP_PLOT_BELOW = 1.0
    ESP_BULGE      = 2.0
    ESP_SCREW_DIR  = "-X"
    _esp_out = {"+X": Vector(1, 0, 0), "-X": Vector(-1, 0, 0),
                "+Y": Vector(0, 1, 0), "-Y": Vector(0, -1, 0)}[ESP_SCREW_DIR]
    for hole_pt in [ESP_HOLE_1, ESP_HOLE_2]:
        plot_bottom_z = hole_pt.z - ESP_PLOT_BELOW
        plot_height = BOX_H - plot_bottom_z
        plot = Part.makeBox(ESP_PLOT_SIZE, ESP_PLOT_SIZE, plot_height,
                            Vector(hole_pt.x - ESP_PLOT_SIZE/2,
                                   hole_pt.y - ESP_PLOT_SIZE/2, plot_bottom_z))
        lid_plate = lid_plate.fuse(plot)
        if ESP_SCREW_DIR in ("+X", "-X"):
            bx = (hole_pt.x + ESP_PLOT_SIZE/2) if ESP_SCREW_DIR == "+X" \
                 else (hole_pt.x - ESP_PLOT_SIZE/2 - ESP_BULGE)
            bulge = Part.makeBox(ESP_BULGE, ESP_PLOT_SIZE, ESP_PLOT_SIZE,
                                 Vector(bx, hole_pt.y - ESP_PLOT_SIZE/2, hole_pt.z - ESP_PLOT_SIZE/2))
        else:
            by = (hole_pt.y + ESP_PLOT_SIZE/2) if ESP_SCREW_DIR == "+Y" \
                 else (hole_pt.y - ESP_PLOT_SIZE/2 - ESP_BULGE)
            bulge = Part.makeBox(ESP_PLOT_SIZE, ESP_BULGE, ESP_PLOT_SIZE,
                                 Vector(hole_pt.x - ESP_PLOT_SIZE/2, by, hole_pt.z - ESP_PLOT_SIZE/2))
        lid_plate = lid_plate.fuse(bulge)
        k = ESP_PLOT_SIZE/2 + ESP_BULGE + 0.5
        start = Vector(hole_pt.x + _esp_out.x * k, hole_pt.y + _esp_out.y * k, hole_pt.z)
        axis  = Vector(-_esp_out.x, -_esp_out.y, -_esp_out.z)
        hole = Part.makeCylinder(M2_R, 8 + ESP_BULGE, start, axis)
        lid_plate = lid_plate.cut(hole)

# ============================================================================
# FIXATION DFPlayer : HOLDER A CLIPS (genere en code, calque sur le holder ESP)
# ============================================================================
# Meme clip avant flexible (levre + fente centrale + fentes laterales) et les
# 2 crochets arriere que le support ESP, mais aux dimensions du DFPlayer.
# Tu entres la taille de la CARTE ; la boite en decoule. Le holder SUIT le
# DFPlayer (meme DF_POS + DF_ROT) et se soude au couvercle.
DF_USE_CLIP    = True    # True = holder a clips ; False = ancien plot a vis
DF_USE_HOLDER  = False   # False = AUCUN holder DFPlayer (la carte est tenue par les lamelles)
DF_BOARD_L     = 20.8    # longueur du DFPlayer (Y local) -- lu dans le STEP
DF_BOARD_W     = 20.8    # largeur  du DFPlayer (X local) -- lu dans le STEP
DF_BOARD_T     = 1.2     # epaisseur du PCB
DF_HOLD_JEU    = 0.5     # jeu autour de la carte dans le logement
DF_HOLD_PROF   = 2.0     # creux sous la carte (degagement composants/pins ; monte si besoin)
DF_HOLD_TROUS  = False   # True = perce 2 trous dans le fond (laisse passer les pins)
# --- parametres des clips (memes que le holder ESP, rarement a toucher) ---
DF_HOLD_MUR     = 1.8    # epaisseur des murs
DF_HOLD_GRADIN  = 0.7    # appui (gradin) sous le bord : + petit = creux + grand, contour interieur + fin
DF_HOLD_EPFOND  = 1.0    # epaisseur du fond
DF_HOLD_EPPOCHE = 2.0    # carte -> dessous de levre
DF_HOLD_EPCLIP  = 1.5    # epaisseur d'accroche du clip
DF_HOLD_EPMUR   = 1.5    # mur au-dessus du gradin
DF_HOLD_AV_LARG = 10.0   # largeur du clip avant flexible
DF_HOLD_AV_GRAB = 1.1    # de combien le BEC du clip avant mord sur la carte (debord)
DF_HOLD_FENTE   = 0.6    # largeur des 2 fentes laterales qui liberent le clip avant
# position des 2 fentes laterales (UNIQUEMENT les fentes, pas le crochet) :
DF_HOLD_FENTE_G = -5.5   # position X de la fente GAUCHE (depuis le centre)
DF_HOLD_FENTE_D = 5.5    # position X de la fente DROITE (depuis le centre)
# --- les petits clips arriere (entoures en rouge) : LISTE, chacun independant ---
# Chaque entree = position X du clip (depuis le centre).
#   [-5, 5] = deux clips     [5] = un seul (a droite)     [] = aucun
# Pour une largeur differente sur un clip precis : mettre (X, largeur) au lieu de X.
#   ex: [(-6, 4), (5, 3)] = un a gauche large de 4, un a droite large de 3
DF_HOLD_AR_POS  = [6.2]   # positions des clips arriere (modifie/ajoute/enleve a volonte)
DF_HOLD_AR_LARG = 2.5           # largeur par defaut d'un clip arriere
DF_HOLD_AR_GRIP = 1.0           # de combien chaque clip arriere mord sur la carte
# --- trou carte SD / connecteur : ouvre une paroi du holder ---
DF_SD_CUT  = True   # True = ouvre une paroi pour acceder a la carte SD
DF_SD_SIDE = "+Y"   # paroi ouverte : "+Y" (= le haut apres pose), "-Y", "+X", "-X"
DF_SD_W    = 16.1   # largeur de l'ouverture
DF_SD_POS  = 0.0    # decalage le long de la paroi (depuis le centre)
# --- degagement local : creuse pour un composant qui depasse (socle carte SD) ---
DF_POCKET      = True   # True = creuse un degagement local dans le holder
DF_POCKET_X    = 4.7   # position X du centre (negatif = GAUCHE, positif = droite)
DF_POCKET_Y    = 10.0    # position Y du centre (positif = HAUT, cote SD)
DF_POCKET_W    = 11.0   # largeur du degagement (X)
DF_POCKET_L    = 3.0   # longueur du degagement (Y)
DF_POCKET_DEEP = 2.0    # de combien on creuse sous le niveau d'appui de la carte
# Le holder SUIT le DFPlayer (meme DF_POS + DF_ROT). Reglages fins :
DF_CLIP_OFFSET = Vector(0, 8, -0.3)  # decalage fin (X, Y, Z monde) pour bien l'emboiter
DF_CLIP_FINE   = 0                 # rotation fine dans le plan du PCB (deg)
DF_CLIP_FLIP   = 0                 # 0/1 : change la FACE (clip cote boitier vs cote couvercle)
DF_CLIP_SPIN   = 0                 # 0/1 : tourne le holder de 180 deg dans son plan
DF_CLIP_FUSE   = True               # True = soude au plateau ; False = piece separee

if DF_USE_HOLDER and DF_USE_CLIP:
    try:
        # ---- parametres (mappes sur le holder ESP paramétrique) ----
        _bw, _bl, _T = DF_BOARD_W, DF_BOARD_L, DF_BOARD_T
        _jeu = DF_HOLD_JEU; _prof = DF_HOLD_PROF
        _mur = DF_HOLD_MUR; _grd = DF_HOLD_GRADIN; _epf = DF_HOLD_EPFOND
        _eppoche = DF_HOLD_EPPOCHE; _epclip = DF_HOLD_EPCLIP; _epmur = DF_HOLD_EPMUR
        _avl = DF_HOLD_AV_LARG; _arl = DF_HOLD_AR_LARG; _argrip = DF_HOLD_AR_GRIP
        _avx = 0.0   # le crochet reste centre
        _grab = DF_HOLD_AV_GRAB
        _eps = 0.02
        _lev_av = 1.0; _av_sail = 2.0; _cham = 1.0
        _lip_tip = 0.5; _lip_bec = 0.1; _lip_bz = 0.5
        _fl_larg = 4.5; _fl_prof = 1.6; _fl_dec = 1.2
        _flc_larg = DF_HOLD_FENTE; _flc_rec = 0.2
        # cotes XY derivees de la carte
        _gx = _bw + _jeu; _gy = _bl + _jeu          # logement
        _LX = _gx + 2*_mur; _LY = _gy + 2*_mur      # boite exterieure
        _vx = _gx - 2*_grd; _vy = _gy - 2*_grd      # trou sous la carte
        # hauteurs
        _hg = _epf + _prof
        _hlb = _hg + _eppoche
        _hcl = _hlb + _epclip
        _hm = _hg + _epmur
        _hch = _hg + _cham
        _avyo = _LY/2.0 + _av_sail
        _fy = -(_gy/2.0 + _fl_dec)
        def _bx(l, p, h, z=0.0):
            return Part.makeBox(l, p, h, Vector(-l/2.0, -p/2.0, z))
        # corps etage
        _clip = _bx(_LX, _LY, _hm)
        _clip = _clip.cut(_bx(_gx, _gy, _hm + _eps, _hg))
        _clip = _clip.cut(_bx(_vx, _vy, _hm + _eps, _epf))
        if DF_HOLD_TROUS:
            for _s in (-1, 1):
                _clip = _clip.cut(Part.makeCylinder(2.0, _epf + 2*_eps, Vector(_s*6.0, 0, -_eps)))
        # degage sous le crochet avant (porte-a-faux) + ouvre le gradin sous la "bouche"
        _dav = _avyo + 1.0 - _gy/2.0
        _clip = _clip.cut(Part.makeBox(_avl, _dav, _hcl + 2*_eps,
                                       Vector(-_avl/2.0 + _avx, -_gy/2.0 - _dav, -_eps)))
        _clip = _clip.cut(Part.makeBox(_avl, _grd + _eps, _hlb - _epf,
                                       Vector(-_avl/2.0 + _avx,
                                              -(_vy/2.0 + _grd/2.0) - (_grd+_eps)/2.0, _epf)))
        # crochets arriere : un par entree de DF_HOLD_AR_POS (independants)
        def _crochet_arr(_xc, _larg):
            _dp = _LY/2.0 - _gy/2.0
            _yc = (_gy/2.0 + _LY/2.0)/2.0
            _mo = Part.makeBox(_larg, _dp + _eps, _hcl - _hm,
                               Vector(_xc - _larg/2.0, _yc-(_dp+_eps)/2.0, _hm))
            _yl = _gy/2.0 - _argrip/2.0
            _le = Part.makeBox(_larg, _argrip + _eps, _hcl - _hlb,
                               Vector(_xc - _larg/2.0, _yl-(_argrip+_eps)/2.0, _hlb))
            return _mo.fuse(_le)
        _arclips = []
        for _item in DF_HOLD_AR_POS:
            if isinstance(_item, (tuple, list)):
                _arclips.append((float(_item[0]), float(_item[1])))
            else:
                _arclips.append((float(_item), _arl))
        for (_axc, _alg) in _arclips:
            _clip = _clip.fuse(_crochet_arr(_axc, _alg))
        # crochet avant flexible : profil (Y,Z) extrude selon X
        _prof_yz = [
            (-_avyo,                       _hcl),
            (-(_gy/2.0 - _lev_av),         _hcl),
            (-(_gy/2.0 - (_grab + 0.4)),   _hlb + _lip_bz),  # bec (mord de _grab, fixe)
            (-(_gy/2.0 - _grab),           _hlb),
            (-_gy/2.0,                     _hlb),
            (-_gy/2.0,                     0.0),
            (-_avyo,                       _hch),
        ]
        _pts = [Vector(0.0, _y, _z) for (_y, _z) in _prof_yz]
        _pts.append(_pts[0])
        _hook = Part.Face(Part.makePolygon(_pts)).extrude(Vector(_avl, 0, 0))
        _hook.translate(Vector(-_avl/2.0 + _avx, 0, 0))
        _hook = _hook.cut(Part.makeBox(_fl_larg, _fl_prof, _hcl - _epf + 2*_eps,
                                       Vector(-_fl_larg/2.0 + _avx, _fy - _fl_prof/2.0, _epf)))
        _clip = _clip.fuse(_hook)
        # 2 fentes laterales (liberent le clip avant -> il flechit)
        _dy = _LY/2.0 - _vy/2.0 + _eps
        _lrg = _flc_larg + _flc_rec
        for _fx in (DF_HOLD_FENTE_G, DF_HOLD_FENTE_D):
            _clip = _clip.cut(Part.makeBox(_lrg, _dy, _hcl + 2*_eps,
                                           Vector(_fx - _lrg/2.0,
                                                  -(_LY/2.0 + _vy/2.0)/2.0 - _dy/2.0, -_eps)))
        # trou carte SD / connecteur : ouvre une paroi (du niveau carte vers le haut)
        if DF_SD_CUT:
            _sdw = DF_SD_W; _sdp = DF_SD_POS
            _z0 = -_eps; _zh = _hcl + 2*_eps          # traversant (ouverture franche)
            if DF_SD_SIDE in ("+Y", "-Y"):
                # part du bord de la cavite (enleve aussi le gradin qui genait)
                _yy = (_vy/2.0 - _eps) if DF_SD_SIDE == "+Y" else (-_LY/2.0 - _eps)
                _ylen = (_LY/2.0 - _vy/2.0) + 2*_eps
                _sd = Part.makeBox(_sdw, _ylen, _zh, Vector(_sdp - _sdw/2.0, _yy, _z0))
            else:
                _xx = (_vx/2.0 - _eps) if DF_SD_SIDE == "+X" else (-_LX/2.0 - _eps)
                _xlen = (_LX/2.0 - _vx/2.0) + 2*_eps
                _sd = Part.makeBox(_xlen, _sdw, _zh, Vector(_xx, _sdp - _sdw/2.0, _z0))
            # la decoupe SD contourne les clips arriere (ne les avale plus)
            _sdmarg = 0.6
            for (_axc, _alg) in _arclips:
                _prot = Part.makeBox(_alg + 2*_sdmarg, _LY + 2.0, _hcl + 4*_eps,
                                     Vector(_axc - _alg/2.0 - _sdmarg, -_LY/2.0 - 1.0, -2*_eps))
                _sd = _sd.cut(_prot)
            _clip = _clip.cut(_sd)
        # degagement local pour un composant qui depasse (ex: socle carte SD)
        if DF_POCKET:
            _pkz0 = _hg - DF_POCKET_DEEP
            _pk = Part.makeBox(DF_POCKET_W, DF_POCKET_L, (_hm - _pkz0) + _eps,
                               Vector(DF_POCKET_X - DF_POCKET_W/2.0,
                                      DF_POCKET_Y - DF_POCKET_L/2.0, _pkz0))
            _clip = _clip.cut(_pk)
        # centre la carte (repos a Z=_hg) sur l'origine locale -> le holder se cale sur DF_POS
        _clip.translate(Vector(0, 0, -(_hg + _T/2.0)))
        # placement : le holder SUIT le DFPlayer (DF_POS + DF_ROT du STEP)
        #  _pre  : flip de FACE (180 deg autour de Y local) -> clip cote boitier
        #  _spin : 180 deg + reglage fin dans le plan du PCB (autour de Z local)
        #  _mount: couche le holder a plat dans le plan du PCB (autour de X)
        _pre   = Rotation(Vector(0, 1, 0), 180 * DF_CLIP_FLIP)
        _spin  = Rotation(Vector(0, 0, 1), 180 * DF_CLIP_SPIN + DF_CLIP_FINE)
        _mount = Rotation(Vector(1, 0, 0), 90)
        _drot  = DF_ROT.multiply(_mount).multiply(_pre).multiply(_spin)
        _clip.Placement = Placement(DF_POS + DF_CLIP_OFFSET, _drot)
        if DF_CLIP_FUSE:
            mount_tgt = mount_tgt.fuse(_clip)
        else:
            _dobj = doc.addObject("Part::Feature", "09_DFPlayer_Holder")
            _dobj.Shape = _clip
            _dobj.ViewObject.ShapeColor = (0.3, 0.6, 0.9)
        App.Console.PrintMessage("Holder DFPlayer cree (suit DF_POS/DF_ROT ; reglages DF_HOLD_* / DF_CLIP_*).\n")
    except Exception as _e:
        App.Console.PrintWarning("Clip DFPlayer echec : " + str(_e) + "\n")
elif DF_USE_HOLDER:
    # --- ANCIEN Plot DFPlayer : 1 SEUL plot CARRE qui depasse pour visser ---
    df_notch_world = DF_ROT.multVec(DF_NOTCH_LOCAL) + Vector(DF_POS.x, DF_POS.y, DF_POS.z)
    DF_PLOT_SIZE = 6.0
    DF_PLOT_OVERSHOOT = 2.0
    plot_top_z = BOX_H
    plot_bottom_z = df_notch_world.z - DF_PLOT_OVERSHOOT
    plot_height = plot_top_z - plot_bottom_z
    df_plot = Part.makeBox(DF_PLOT_SIZE, DF_PLOT_SIZE, plot_height,
                           Vector(df_notch_world.x - DF_PLOT_SIZE/2,
                                  df_notch_world.y - DF_PLOT_SIZE/2,
                                  plot_bottom_z))
    mount_tgt = mount_tgt.fuse(df_plot)
    df_hole = Part.makeCylinder(M25_R, 8,
                                Vector(df_notch_world.x, df_notch_world.y - DF_PLOT_SIZE/2 - 0.5, df_notch_world.z),
                                Vector(0, 1, 0))
    mount_tgt = mount_tgt.cut(df_hole)

# --- Plot SW-520D : 1 plot CARRE independant ---
sw_plot_bottom_z = SW_PLOT_Z_TOP - SW_PLOT_OVERSHOOT
sw_plot_height = BOX_H - sw_plot_bottom_z
sw_plot = Part.makeBox(SW_PLOT_SIZE, SW_PLOT_SIZE, sw_plot_height,
                       Vector(SW_PLOT_X - SW_PLOT_SIZE/2,
                              SW_PLOT_Y - SW_PLOT_SIZE/2,
                              sw_plot_bottom_z))
lid_plate = lid_plate.fuse(sw_plot)   # patte SW soudee au COUVERCLE
sw_hole = Part.makeCylinder(M3_R, 8,
                            Vector(SW_PLOT_X - SW_PLOT_SIZE/2 - 0.5, SW_PLOT_Y, SW_PLOT_Z_TOP),
                            Vector(1, 0, 0))
lid_plate = lid_plate.cut(sw_hole)

# ============================================================================
# LAMELLES DE MAINTIEN (brident les cartes ; la moobox se retourne)
# ============================================================================
if LAM_USE and MOUNT_ON_PLATEAU and plateau is not None:
    _lam_n = 0
    for (_p1, _p2, _lctz) in LAM_LIST:
        _cx = (_p1[0] + _p2[0]) / 2.0
        _cy = (_p1[1] + _p2[1]) / 2.0
        _dx = _p2[0] - _p1[0]; _dy = _p2[1] - _p1[1]
        _span = math.hypot(_dx, _dy)                 # distance entre les 2 vis
        _ang  = math.degrees(math.atan2(_dy, _dx))
        _blen = _span + 2 * LAM_FOOT                 # barre = portee + matiere aux 2 bouts
        # barre posee sur le dessus de la carte, percee aux 2 bouts (sx = +/- span/2)
        _bar = Part.makeBox(_blen, LAM_W, LAM_THK, Vector(-_blen/2.0, -LAM_W/2.0, _lctz))
        for _sx in (-_span/2.0, _span/2.0):
            _bar = _bar.cut(Part.makeCylinder(LAM_SCREW_R, LAM_THK + 2, Vector(_sx, 0, _lctz - 1)))
        _bar.Placement = Placement(Vector(_cx, _cy, 0), Rotation(Vector(0, 0, 1), _ang))
        _lam_n += 1
        _lo = doc.addObject("Part::Feature", "11_Lamelle_%d" % _lam_n)
        _lo.Shape = _bar
        try: _lo.ViewObject.ShapeColor = (0.92, 0.55, 0.10)
        except Exception: pass
        # 2 bossages (aux extremites) fusionnes au plateau + avant-trous
        _bh = max(0.2, (_lctz - LAM_PRELOAD) - PLATEAU_Z_TOP)
        for _sx in (-_span/2.0, _span/2.0):
            _boss = Part.makeCylinder(LAM_BOSS_OD/2.0, _bh, Vector(_sx, 0, PLATEAU_Z_TOP))
            _boss = _boss.cut(Part.makeCylinder(LAM_BOSS_PILOT, _bh + PLATEAU_THK + 2,
                              Vector(_sx, 0, PLATEAU_Z_TOP - PLATEAU_THK - 1)))
            _boss.Placement = Placement(Vector(_cx, _cy, 0), Rotation(Vector(0, 0, 1), _ang))
            mount_tgt = mount_tgt.fuse(_boss)

# ============================================================================
# FINALISE PLATEAU (recupere les holders fusionnes) + EXPORT COUVERCLE
# ============================================================================
if MOUNT_ON_PLATEAU and plateau is not None:
    plateau = mount_tgt
    plateau_obj = doc.addObject("Part::Feature", "10_Plateau")
    plateau_obj.Shape = plateau
    plateau_obj.ViewObject.ShapeColor = (0.70, 0.75, 0.82)
else:
    lid_plate = mount_tgt

lid = lid_plate
lid_obj = doc.addObject("Part::Feature", "02_Box_Lid")
lid_obj.Shape = lid

PRINT_MODE = True         # True = pose les pieces a plat, cote a cote (pour imprimer/exporter)
PRINT_GAP  = 20.0         # espace entre les pieces (mm)

def _lay_flat_print(obj, x_target):
    # pose la piece a plat (mini Z = 0) et centree en X sur x_target
    if obj is None:
        return
    _bb = obj.Shape.BoundBox
    obj.Placement = Placement(
        Vector(x_target - _bb.Center.x, -_bb.Center.y, -_bb.ZMin),
        Rotation())

if PRINT_MODE:
    _parts = [body_obj, lid_obj]
    if MOUNT_ON_PLATEAU and plateau is not None:
        _parts.append(plateau_obj)
    _dfh = doc.getObject("09_DFPlayer_Holder")   # present seulement si DF_CLIP_FUSE = False
    if _dfh is not None:
        _parts.append(_dfh)
    _pstep = 2 * R_OUT + PRINT_GAP
    _x = -_pstep * (len(_parts) - 1) / 2.0       # rangee centree sur l'origine
    for _p in _parts:
        _lay_flat_print(_p, _x)
        _x += _pstep
else:
    lid_obj.Placement = Placement(Vector(0, 0, LID_OFFSET), Rotation())

lid_obj.ViewObject.ShapeColor = (0.85, 0.85, 0.9)

# ============================================================================
# IMPORT DES STEPS DES COMPOSANTS
# ============================================================================
def import_step(name, filename, position, rotation, color, z_extra_offset=0):
    path = os.path.join(STEP_DIR, filename)
    if not os.path.exists(path):
        App.Console.PrintWarning("Fichier introuvable : " + path + "\n")
        return None
    obj = doc.addObject("Part::Feature", name)
    shape = Part.Shape()
    shape.read(path)
    obj.Shape = shape
    final_pos = Vector(position.x, position.y, position.z + z_extra_offset)
    obj.Placement = Placement(final_pos, rotation)
    obj.ViewObject.ShapeColor = color
    return obj

if not PRINT_MODE:
    import_step("03_LiPo_Battery", STEP_FILES["battery"], BAT_POS, BAT_ROT, (0.4, 0.4, 0.5))
    import_step("04_Speaker_20mm", STEP_FILES["speaker"], SPK_POS, SPK_ROT, (0.2, 0.2, 0.2), z_extra_offset=LID_OFFSET)
    import_step("05_ESP32_C3_Supermini", STEP_FILES["esp32"],    ESP_POS, ESP_ROT, (0.1, 0.4, 0.2))
    import_step("06_microSD_Breakout",   STEP_FILES["microsd"],  SD_POS,  SD_ROT,  (0.20, 0.55, 0.75))
    import_step("06b_MAX98357A_Amp",     STEP_FILES["max98357"], MAX_POS, MAX_ROT, (0.75, 0.35, 0.20))
    import_step("07_SW520D_Sensor",      STEP_FILES["sw520d"],   SW_POS,  SW_ROT,  (0.85, 0.7, 0.1), z_extra_offset=LID_OFFSET)

doc.recompute()

try:
    import FreeCADGui as Gui
    Gui.SendMsgToActiveView("ViewFit")
    Gui.activeDocument().activeView().viewAxonometric()
except Exception:
    pass

App.Console.PrintMessage("\n=== Boite a meuh v15 - encoche SD + ESP recule/boursoufle ===\n")
App.Console.PrintMessage("BOX_H = " + str(BOX_H) + " mm\n")
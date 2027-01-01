"""Writes src/names.inc: what each thing of the game is called, what it is, and its size in cells.
From Kerosene's lists (MIT, third_party/kerosene). The sizes are KEVLAR's own: the game has no grid.
    python tools/make_names.py
"""
import pathlib, re

here = pathlib.Path(__file__).resolve().parent.parent
src = here / "third_party/kerosene"
# category: kind, cells across, cells down, picture of the prototype
GUNS = {"Assault Rifles": ("long_gun", 5, 2, "rifle"), "Rifles": ("long_gun", 5, 2, "rifle"), "Shotguns": ("long_gun", 5, 2, "shotgun"),
        "Sniper Rifles": ("long_gun", 6, 2, "sniper"), "Machine Guns": ("long_gun", 6, 2, "mg"), "SMGs": ("long_gun", 4, 2, "smg"),
        "Launchers": ("long_gun", 6, 2, "launcher"), "Pistols": ("handgun", 2, 2, "pistol"), "Revolvers": ("handgun", 2, 2, "revolver"),
        "Special Guns": ("handgun", 2, 2, "pistol"), "Story & NPC Versions": ("long_gun", 5, 2, "rifle"),
        "Knives & Blades": ("melee", 2, 1, "knife"), "Bats, Clubs & Tools": ("melee", 4, 1, "bat"), "Sports & Toys": ("melee", 3, 1, "bat"),
        "Throwables": ("throwable", 1, 1, "grenade"), "Gadgets": ("tool", 2, 1, "toolbox")}
THINGS = {"Health & Boosts": ("medical", 1, 1, "pills"), "Tools & Lures": ("tool", 1, 1, "toolbox"), "Food & Drink": ("consumable", 1, 1, "food"),
          "Supplies & Salvage": ("misc", 2, 2, "box"), "Story Items": ("misc", 1, 1, "box"), "Contraband & Cash": ("misc", 1, 1, "box"),
          "Valuables & Watches": ("misc", 1, 1, "gem")}
# Counted, not laid out: 77 % of what there is, and none of it is used.
COLLECTION = ("Hunting & Wildlife", "STAKS Cards", "Notes, Photos & Letters", "Treasures & Relics", "Books & Movies", "Memberships & Passes", "Magazines & Comics")
WORN = {"T-Shirts & Tops": ("torso", 2, 2, "tshirt"), "Shirts": ("torso", 2, 2, "tshirt"), "Sweatshirts": ("torso", 2, 2, "jacket"), "Hoodies": ("torso", 2, 2, "jacket"),
        "Jackets & Coats": ("torso", 3, 2, "jacket"), "Vests & Gilets": ("torso", 2, 2, "vest"), "Bras & Bikini Tops": ("torso", 1, 1, "tshirt"),
        "Bodysuits & Swimsuits": ("torso", 2, 2, "tshirt"), "Dresses & Jumpsuits": ("torso", 2, 3, "dress"), "Coveralls & Unitards": ("torso", 2, 3, "dress"),
        "Pants": ("pants", 2, 2, "pants"), "Shorts": ("pants", 2, 1, "shorts"), "Skirts": ("pants", 2, 1, "shorts"), "Bikini Bottoms & Leggings": ("pants", 1, 1, "shorts"),
        "Leggings": ("pants", 1, 2, "pants"), "Shoes": ("shoes", 2, 1, "boots"), "Socks": ("shoes", 1, 1, "boots"), "Hats & Caps": ("head", 2, 1, "cap"),
        "Helmets": ("head", 2, 2, "helmet"), "Masks": ("face", 1, 1, "mask"), "Glasses": ("eyes", 1, 1, "glasses"), "Headphones & Earbuds": ("head", 1, 1, "headphones"),
        "Necklaces & Chains": ("accessory", 1, 1, "necklace"), "Watches": ("accessory", 1, 1, "watch"), "Bracelets": ("accessory", 1, 1, "watch"),
        "Rings": ("accessory", 1, 1, "gem"), "Gloves": ("gloves", 1, 1, "gloves"), "Bags": ("back", 3, 3, "backpack"), "Body Armor": ("vest", 3, 3, "vest"),
        "Outfits & Uniforms": ("torso", 2, 3, "dress")}
# One by one: what a category is too coarse for. Name in French, kind, size, picture.
OWN = {"Binoculars": ("Jumelles", "tool", 2, 1, "binoculars"), "Binoculars #2": ("Jumelles 2", "tool", 2, 1, "binoculars"), "Camera": ("Appareil photo", "tool", 2, 1, "camera"),
       "Fishing Rod": ("Canne à pêche", "tool", 5, 1, "rod"), "Flashlight": ("Lampe torche", "tool", 2, 1, "flashlight"), "Gas Can": ("Jerrican", "tool", 2, 2, "jerrican"),
       "Metal Detector": ("Détecteur de métaux", "tool", 5, 1, "detector"), "Parachute": ("Parachute", "tool", 3, 3, "backpack"),
       "Flash Grenade": ("Grenade aveuglante", "throwable", 1, 1, "grenade"), "Frag Grenade": ("Grenade à fragmentation", "throwable", 1, 1, "grenade"),
       "Molotov": ("Cocktail Molotov", "throwable", 1, 1, "molotov"), "Sticky Bomb": ("Bombe collante", "throwable", 1, 1, "c4"),
       "Adrenaline": ("Adrénaline", "medical", 1, 1, "syringe"), "Zombix": ("Zombix", "medical", 1, 1, "pills"), "First Aid Kit": ("Trousse de secours", "medical", 2, 2, "medkit"),
       "Trauma Kit": ("Trousse de traumatologie", "medical", 2, 2, "medkit"), "Ammo Pack": ("Pack de munitions", "medical", 2, 1, "ammo"), "Explosives Pack": ("Pack d'explosifs", "medical", 2, 1, "c4"),
       "Energy Bar": ("Barre énergétique", "medical", 1, 1, "food"), "Cigarettes": ("Cigarettes", "medical", 1, 1, "box"),
       "Lockpick": ("Crochet", "tool", 1, 1, "toolbox"), "Bolt Cutters": ("Coupe-boulons", "tool", 3, 1, "toolbox"), "Screwdriver": ("Tournevis", "tool", 1, 1, "toolbox"),
       "Prybar": ("Pied-de-biche court", "tool", 2, 1, "bat"), "Flash Drive": ("Clé USB", "tool", 1, 1, "box"), "Cable Tie": ("Collier de serrage", "tool", 1, 1, "box"),
       "Small Saltwater Lure": ("Petit leurre, mer", "tool", 1, 1, "lure"), "Medium Saltwater Lure": ("Leurre moyen, mer", "tool", 1, 1, "lure"), "Large Saltwater Lure": ("Grand leurre, mer", "tool", 1, 1, "lure"),
       "Small Freshwater Lure": ("Petit leurre, eau douce", "tool", 1, 1, "lure"), "Medium Freshwater Lure": ("Leurre moyen, eau douce", "tool", 1, 1, "lure"), "Candy Cane Lure": ("Leurre sucre d'orge", "tool", 1, 1, "lure"),
       "Brass Knuckles": ("Poing américain", "melee", 1, 1, "box"), "Flashlight (Male)": ("Lampe", "tool", 2, 1, "flashlight"), "Stash Bag of Cash": ("Sac de billets", "bag", 3, 2, "duffel"),
       "Stash Bag of Narcotics": ("Sac de drogue", "bag", 3, 2, "duffel"), "Pistol (Story Version)": ("Pistolet (histoire)", "handgun", 2, 2, "pistol")}

# Loot of the stash bags: one cell each.
LOOT = {'Marked Bills': 'Billets marqués', 'Marked Bills #2': 'Billets marqués 2', 'Marked Bills #3': 'Billets marqués 3', 'Marked Bills #4': 'Billets marqués 4', 'Marked Bills #5': 'Billets marqués 5', 'Cash Stacks': 'Liasses de billets', 'Cash Cassette': 'Cassette de billets', 'Cash': 'Argent liquide', 'Cocaine': 'Cocaïne', 'Half Brick Cocaine': 'Demi-brique de cocaïne', 'Skimmed Brick of Cocaine': 'Brique de cocaïne entamée', 'Weed': 'Herbe', 'Pills': 'Pilules', 'Ecstasy': 'Ecstasy', 'Crystal': 'Crystal', 'Shrooms': 'Champignons', 'Acid': 'Acide', 'Anabolics': 'Anabolisants', 'Cannabis Vape Oil': 'Huile de cannabis', 'Jewelry': 'Bijoux', 'Jewelry #2': 'Bijoux 2', 'Precious Jewelry': 'Bijoux précieux', 'Imitation Jewelry': 'Faux bijoux', 'Gems': 'Pierres précieuses', 'Gold': 'Or'}
OWN.update({k: (v, "loot", 1, 1, "gem" if k in ("Gems", "Gold") or "Jewelry" in k else "cash" if "Bills" in k or "Cash" in k else "brick") for k, v in LOOT.items()})

rows = {}
def put(h, name, what):
    rows.setdefault(h, (name, *what))
for f, table in (("weapons.txt", GUNS), ("items.txt", THINGS)):
    for line in (src / f).read_text(encoding="utf-8").splitlines():
        p = line.split("|")
        if not re.fullmatch(r"0x[0-9A-F]{8}", p[0]):
            continue
        if p[1] in OWN:
            put(p[0], OWN[p[1]][0], OWN[p[1]][1:])
        elif p[2] in table:
            put(p[0], p[1], table[p[2]])
        elif p[2] in COLLECTION:
            put(p[0], p[1], ("collection", 1, 1, "box"))
        elif p[2] not in ("Hidden & Unused",):
            raise SystemExit(f"{f}: no rule for {p[2]}")
inc = (src / "catalog.inc").read_text(encoding="utf-8")
block = lambda name: inc[inc.index(name):inc.index("\n};", inc.index(name))]
unq = lambda s: s.replace('\\"', '"').replace("\\\\", "\\")
words = [unq(w) for w in re.findall(r'"((?:[^"\\]|\\.)*)"', block("kStr[]"))]
cats = [(n, int(g)) for n, g in re.findall(r'\{"([^"]+)", (\d)', block("kCats[]"))]
for h, c, n, v in re.findall(r"\{(0x[0-9A-F]{8})u, (\d+), (\d+), (\d+),", block("kItems[]")):
    cat, group = cats[int(c)]
    if group == 0 and cat in WORN:
        name, extra = words[int(n)], words[int(v)]
        slot, w, d, pic = WORN[cat]
        put(h, f"{name} ({extra})" if extra and extra != name else name, ("worn:" + slot, w, d, pic))
quote = lambda s: '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'
out = ["// Made by tools/make_names.py from Kerosene's lists (MIT, third_party/kerosene). Sorted by code."]
for h in sorted(rows, key=lambda x: int(x, 16)):
    name, kind, w, d, pic = rows[h]
    out.append(f"{{{h}u, {quote(name)}, {quote(kind)}, {w}, {d}, {quote(pic)}}},")
(here / "src/names.inc").write_text("\n".join(out) + "\n", encoding="utf-8")
print(len(rows), "names")

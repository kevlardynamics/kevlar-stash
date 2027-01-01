"""Which commands of the game the plugin's own code uses, by name. Any that is not on this list fails the build, so that one which
changes something cannot come in unnoticed. What was taken over from Deep Pockets and Kerosene is pinned as it was looked at."""
import hashlib, pathlib, re
here = pathlib.Path(__file__).resolve().parent.parent
names = {int(i, 16): n for n, i in re.findall(r"(\w+)\([^)]*\) \{ (?:return )?vh::invoke<[^>]*>\((0x[0-9A-F]+)ull", (here / "third_party/vicehook/inc/natives.h").read_text(encoding="utf-8"))}
ANSWER = {0x6471F11FF69D8A77, 0xD1F0E9882BD42914, 0x6F9A64F38E2B40A7, 0x20D007B80AB8D37F, 0xCFF4391AEED220A9, 0x9351E011CE38F58E, 0x5C09919CEC2DCB5D, 0xE7A37576779202C1,
          0x3B546F7668FF1710, 0xD4C7C4BB3265B7A0, 0x0368842118780FA2, 0x465FE2ABC5781BB4, 0x2BD74AAD0D65E791, 0xA30CCB4C6C838EE9, 0xCD94608B80152C74, 0xAA86B93EC62DDFCE, 0x2398539F4790833D,
          0x4C80A64DFE011982, 0x6C660BB25792A0F9, 0x098A5D55219FEBD4}
BAGS = {0x7145869C1D7EF209: "loot from one bag into another", 0x89A26B655BE4EE2C: "an empty bag", 0x9B10D2F10DC7C11E: "ties a bag to its record", 0x42E65B68B32C7387: "the thing of an empty bag goes",
        0xF7D1A79123E63D77: "a made bag stays", 0xB91E61D3008BA4FC: "loads the way to carry", 0x0CA3380A0F4B08A6: "bag onto the body"}  # bags.cpp alone
ANSWER |= {0x8A50F6947A775EB4, 0x49FBF18A3B499F38}  # unlocked, visible: for coffre.txt
ANSWER |= {0x6DEF2C9A2589560C, 0x58EB2497FA5FEFF1, 0x442FF77C7FBBDA3B, 0x390A1492955C235D, 0x0742F4121381B7F0}  # what is in the hand, and what is done with it
ANSWER |= {0x8E62ADF720093A6E, 0x31226DE2E6DC2476}  # how much is left of it, and of how much
ANSWER |= {0x4F1ED7B7E7660CD7}  # a place beside a car
ANSWER |= {0x55B7A478431ADA8F, 0xB0D3D66927F932D5, 0x0A39FD3BB0CC7794, 0x7B5833A6470AD5C0}
KEYS_BAGS = {0xCC8B2EC5037E818D, 0xD21B3990DF027728}
CHANGE = {0xFC28595CA0088AF6: "guns in and out of the trunk, as the trunk's own screen does it", 0xAF7AB7A9697D509F: "how fast time goes, while the inventory is open",
          0xE9500D321E10C3ED: "stops eating, drinking or smoking", 0x1AFD2C98310B39A2: "drops what is in the hand", 0x09D93418D2E643B2: "may a thing be used now", 0xABA16E88DDC31078: "uses a thing, as Deep Pockets does"}  # act.cpp alone
KEYS = {0xC3A7C04FCEDDF9DB}  # of a picture: no command
PINNED = {
    "third_party/deeppockets/act.cpp": "3b87b140ede5ff57555c30a12f81a9a4b2c41f78bea656ee0779f528e5a79dc1",
    "third_party/deeppockets/game.cpp": "ba3cc237b5f3e5685672d79071f5d7dfae8188f0719ed59e9f1ba286d402d342",
    "third_party/deeppockets/db.cpp": "da9404b97aee1d78b4796efdb2c527b4e6d7b90eda083770163905c3cfb3338e",
    "third_party/deeppockets/core.cpp": "821760841a9dbb5d772bdbc4a128b79c9cb871cf43427bd15f3f523a62d23720",
    "third_party/deeppockets/art.cpp": "f2f8ac0f278804e6a3eab49ffbb9100206cf97467ca442c4e822cce46800a9e0",  # with one line of KEVLAR: image(), which draws a photograph
    "third_party/kerosene/metaped.cpp": "88d9102d8f96a4afa983c7c37ad025baf7eeeba933194e6a96a82a787a938f82",
}
bad = 0
for f in sorted((here / "src").glob("*.[ch]*")):
    text = f.read_text(encoding="utf-8")
    for i in sorted({int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{15,16})ull", text)}):
        kind = "answers" if i in ANSWER else "key" if i in KEYS else "CHANGES: " + CHANGE[i] if i in CHANGE and f.name == "act.cpp" else "CHANGES: " + BAGS[i] if i in BAGS and f.name == "bags.cpp" else "key" if i in KEYS_BAGS else "NOT ALLOWED"
        bad += kind == "NOT ALLOWED"
        print(f"{f.name:12} {i:016X} {kind:8} {names.get(i, '')}")
    if f.name == "bags.cpp":  # the one thing that may be made: the bag that is taken, once in the file
        text = text.replace("spawnObject(kModel, at, &thing)", "", 1)
    if re.search(r"\b(natives\.h|spawn\w+|WriteProcessMemory|memWrite|hookInstall|giveItem|giveWeapon)\b", text):
        bad += 1
        print(f"{f.name}: uses something it must not")
for f, sha in PINNED.items():
    if hashlib.sha256((here / f).read_bytes()).hexdigest() != sha:
        bad += 1
        print(f"{f}: changed since it was looked at")
# The stand-in for a simulator must never be built in again: with it no clothes can be put on.
if "_MSC_VER" in re.sub(r"//.*", "", (here / "third_party/kerosene/metaped.cpp").read_text(encoding="utf-8")):
    bad += 1
    print("metaped.cpp: the half for the game is left out")
raise SystemExit(1 if bad else 0)

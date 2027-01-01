"""Makes src/places.h, the cities that can be chosen as the location.
Usage: python make_places.py places.csv ../src/places.h

places.csv is the list of places of alerts.in.ua, linked in its API documentation
(columns: number, name, type, notes; each region is followed by its districts, and
each district by its communities). The screen has English letters only, so names are
written with the official Ukrainian transliteration. Coordinates, for the weather, come
from the geocoding service of open-meteo.com."""
import csv, json, re, sys, time, urllib.parse, urllib.request
from concurrent.futures import ThreadPoolExecutor

REGIONS = {3: "Khmelnytskyi", 4: "Vinnytsia", 5: "Rivne", 8: "Volyn", 9: "Dnipropetrovsk", 10: "Zhytomyr",
           11: "Zakarpattia", 12: "Zaporizhzhia", 13: "Ivano-Frankivsk", 14: "Kyiv", 15: "Kirovohrad", 16: "Luhansk",
           17: "Mykolaiv", 18: "Odesa", 19: "Poltava", 20: "Sumy", 21: "Ternopil", 22: "Kharkiv", 23: "Kherson",
           24: "Cherkasy", 25: "Chernihiv", 26: "Chernivtsi", 27: "Lviv", 28: "Donetsk"}
LETTERS = dict(zip("абвгґдежзиійклмнопрстуфхцчшщьюя", "a b v h g d e zh z y i i k l m n o p r s t u f kh ts ch sh shch  iu ia".split(" ")))
LETTERS.update({"є": "ie", "ї": "i"})
FIRST = {"є": "ye", "ї": "yi", "й": "y", "ю": "yu", "я": "ya"}
# Cities that the list names only by their community: city, start of the community's name, region.
MORE = """Умань Уманськ 24;Сміла Смілянськ 24;Канів Канівськ 24;Золотоноша Золотоніськ 24;Звенигородка Звенигородськ 24
Бахмут Бахмутськ 28;Донецьк Донецьк 28;Покровськ Покровськ 28;Дружківка Дружківськ 28;Костянтинівка Костянтинівськ 28
Лиман Лиманськ 28;Добропілля Добропільськ 28;Мирноград Мирноградськ 28;Волноваха Волноваськ 28;Вишгород Вишгородськ 14
Вишневе Вишнев 14;Боярка Боярськ 14;Подільськ Подільськ 18;Болград Болградськ 18;Рені Ренійськ 18
Кілія Кілійськ 18;Гайсин Гайсинськ 4;Тульчин Тульчинськ 4;Бар Барськ 4;Здолбунів Здолбунівськ 5;Костопіль Костопільськ 5
Ківерці Ківерцівськ 8;Камінь-Каширський Камінь-Каширськ 8;Збараж Збаразьк 21;Гадяч Гадяцьк 19;Мерефа Мереф 22;Дергачі Дергачівськ 22
Берестин Берестинськ 22;Балаклія Балаклійськ 22;Верхньодніпровськ Верхньодніпровськ 9;Підгородне Підгородненськ 9
Апостолове Апостолівськ 9;П'ятихатки П'ятихатськ 9;Скадовськ Скадовськ 23;Генічеськ Генічеськ 23;Берислав Бериславськ 23
Пологи Пологівськ 12;Оріхів Оріхівськ 12;Гуляйполе Гуляйпільськ 12;Новий-Буг Новобузьк 17;Новоукраїнка Новоукраїнськ 15
Долинська Долинськ 15;Гайворон Гайворонськ 15;Золочів Золочівськ 27;Яворів Яворівськ 27;Броди Бродівськ 27;Сторожинець Сторожинецьк 26"""


# Where the geocoding service uses another spelling, and what it does not have.
OTHER_NAMES = dict(pair.split(":") for pair in """Balakliia:Balakliya Berdiansk:Berdyansk Boiarka:Boyarka Chuhuiv:Chuhuyiv
Haisyn:Haysyn Haivoron:Hayvoron Izium:Izyum Izmail:Izmayil Kamianske:Kamyanske Kiliia:Kiliya Kostiantynivka:Kostyantynivka
Koziatyn:Kozyatyn Krasnopillia:Krasnopillya Liubomyl:Lyuboml Lokhvytsia:Lokhvytsya Makiivka:Makiyivka Mizhhiria:Mizhhirya
Novoukrainka:Novoukrayinka Piatykhatky:Pyatykhatky Sloviansk:Slovyansk Trostianets:Trostyanets Vatutine:Bahacheve
Yenakiieve:Yenakiyeve Yuzhnoukrainsk:Pivdennoukrainsk Zaporizhzhia:Zaporizhzhya""".split())
KNOWN = {"Kadiivka": (4857, 3864), "Molodohvardiisk": (4834, 3966), "Kamianets-Podilskyi": (4868, 2659), "Zviahel": (5058, 2763),
         "Mykolaiv": (4697, 3199), "Pidhorodne": (4858, 3510), "Pyriatyn": (5024, 3251), "Tiachiv": (4801, 2357)}


def coordinates(ukrainian, name, region):
    """Of the biggest place with this name in the region, in hundredths of a degree."""
    if name in KNOWN:
        return KNOWN[name]
    for query in (OTHER_NAMES.get(name, ukrainian), name):
        url = "https://geocoding-api.open-meteo.com/v1/search?count=20&countryCode=UA&language=en&name=" + urllib.parse.quote(query)
        for attempt in range(4):
            try:
                found = json.load(urllib.request.urlopen(url, timeout=30)).get("results", [])
                break
            except OSError:
                time.sleep(2 + attempt * 3)
        else:
            sys.exit("The geocoding service does not answer")
        good = [f for f in found if f.get("feature_code", "").startswith("PPL") and f["feature_code"] != "PPLX"
                and (not region or f.get("admin1", "").lower().replace("'", "").startswith(region[:6].lower()))]
        if good:
            best = max(good, key=lambda f: f.get("population") or 0)
            if (best.get("population") or 0) < 5000:
                print("small, check:", name, best["name"], best.get("admin1"), best.get("population"), best["latitude"], best["longitude"])
            return round(best["latitude"] * 100), round(best["longitude"] * 100)
    return None


def english(name):
    def word(m):
        w = re.sub("['\u2019\u02bc]", "", m.group().lower()).replace("зг", "z\0")
        s = "".join("gh" if c == "\0" else FIRST.get(c, LETTERS.get(c, c)) if i == 0 else LETTERS.get(c, c) for i, c in enumerate(w))
        return s[:1].upper() + s[1:]
    return re.sub("[^ -]+", word, name)


places, region, district, communities, ukrainian, spelling = [], 0, 0, [], {}, {}
for row in csv.reader(open(sys.argv[1], encoding="utf-8")):
    if not row or not row[0].isdigit():
        continue
    uid, name, kind, notes = int(row[0]), row[1].strip(), row[2], row[3]
    if kind == "Область":
        if uid == 29:  # Crimea is listed inside another region, without places of its own
            continue
        region, district = uid, 0
        ukrainian[uid] = name
    elif kind == "Район":
        district = uid
    elif name.startswith("м. "):
        city = english(name[3:].split(" та ")[0].strip())
        spelling[city] = name[3:].split(" та ")[0].strip().replace("\u2019", "'")
        if kind == "Громада":  # some big cities have alerts of their own, apart from their district
            places.append((city, region, 0 if "окремо" in notes else district, uid))
        else:
            places.append((city, uid, 0, uid))
    else:
        communities.append((name.replace("\u2019", "'"), region, district, uid))
for entry in re.split("[;\n]", MORE):
    city, start, where = entry.split()
    found = [c for c in communities if c[0].startswith(start) and c[1] == int(where)]
    if len(found) == 1:
        spelling[english(city.replace("-", " ") if city == "Новий-Буг" else city)] = city.replace("Новий-Буг", "Новий Буг")
        places.append((english(city.replace("-", " ") if city == "Новий-Буг" else city),) + found[0][1:])
    else:
        print("left out:", city, found)
places = sorted((n.replace("Nova-Odesa", "Nova Odesa"), *rest) for n, *rest in map(tuple, places))
regions = {**REGIONS, 30: "", 31: ""}
assert all(r in regions for _, r, _, _ in places)
spelling["Nova Odesa"] = "Нова Одеса"
with ThreadPoolExecutor(6) as pool:
    where = list(pool.map(lambda p: coordinates(spelling[p[0]], p[0], regions[p[1]]), places))
missing = [p[0] for p, w in zip(places, where) if not w]
if missing:
    sys.exit("No coordinates, add to OTHER_NAMES: " + ", ".join(missing))
out = ["// Generated by tools/make_places.py from the list of places of alerts.in.ua.", "#pragma once", "",
       "// district 0: the city has alerts of its own; those of its district and region do not count for it.",
       "// lat, lon: in hundredths of a degree.",
       "struct Place { const char *name; uint8_t region; uint16_t district; uint16_t uid; int16_t lat, lon; };",
       "static const Place PLACES[] = {"]
out += [f'    {{"{n}", {r}, {d}, {u}, {w[0]}, {w[1]}}},' for (n, r, d, u), w in zip(places, where)]
out += ["};", "", "static const char *regionName(int region) {", "  switch (region) {"]
out += [f'    case {r}: return "{n}";' for r, n in regions.items() if n]
out += ['    default: return "";', "  }", "}", "", "// As in the replies of alerts.in.ua.", "static const char *regionInReplies(int region) {", "  switch (region) {"]
out += [f'    case {r}: return "{n}";' for r, n in ukrainian.items()]
out += ['    default: return "";', "  }", "}"]
open(sys.argv[2], "w", newline="\n", encoding="utf-8").write("\n".join(out) + "\n")
print(len(places), "cities")

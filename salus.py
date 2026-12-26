import getpass, hashlib, json, os, sys
import xml.etree.ElementTree as ET
import requests

# Хмара Salus (Arrayent), через яку працює застосунок RT310i
HOST = "https://sal-emea-p01-api.arrayent.com"
LOGIN_URL = HOST + "/acc/applications/SalusService/sessions"
API_URL = HOST + "/zdk/services/zamapi/"

cfg_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "salus_config.json")
cfg = json.load(open(cfg_path, encoding="utf-8"))

email = cfg.get("email") or os.environ.get("SALUS_EMAIL") or input("Email Salus: ").strip()
password = cfg.get("password") or os.environ.get("SALUS_PASSWORD") or getpass.getpass("Пароль Salus: ")


def md5(text):
    return hashlib.md5(text.encode()).hexdigest()


def login():
    hashes = [md5(password)]
    # Старі акаунти зберігали пароль лише з літер і цифр
    stripped = "".join(c for c in password if c.isascii() and c.isalnum())
    if stripped != password:
        hashes.append(md5(stripped))
    for h in hashes:
        data = requests.post(LOGIN_URL, json={"username": email, "password": h}, timeout=30).json()
        if "securityToken" in data:
            return data["securityToken"], str(data["userId"])
    sys.exit(f"Не вдалося увійти в Salus: {data.get('errorMessage') or data.get('ErrorMessage') or data}")


def local(tag):
    return tag.rsplit("}", 1)[-1]


def call(method, token, **params):
    params["secToken"] = token
    root = ET.fromstring(requests.post(API_URL + method, data=params, timeout=30).text)
    for el in root.iter():
        if local(el.tag) == "errorCode":
            msg = next((e.text for e in root.iter() if local(e.tag) == "errorMessage"), "")
            sys.exit(f"Помилка Salus {method}: {el.text} {msg}")
    return root


def items(root, name):
    return [{local(c.tag): c.text for c in el} for el in root.iter() if local(el.tag) == name]


def temp(value):
    if value in (None, ""):
        return None
    v = int(value)
    return {5000: "помилка датчика", 7000: "нижче діапазону", 8000: "вище діапазону"}.get(v, v / 100)


token, user_id = login()
devices = items(call("getDeviceList", token, userId=user_id), "devList")
if not devices:
    sys.exit("Термостатів не знайдено в акаунті")

for dev in devices:
    params = {"devId": dev["devId"]}
    if dev.get("typeId"):
        params["deviceTypeId"] = dev["typeId"]
    attrs = {a.get("name"): a.get("value") for a in items(call("getDeviceAttributesWithValues", token, **params), "attrList")}
    print(f"=== {attrs.get('desc') or dev.get('devName') or dev['devId']} ===")
    print("Температура в кімнаті °C:", temp(attrs.get("A84")))
    print("Задана температура °C:", temp(attrs.get("A85")))
    print("Котел гріє:", "так" if attrs.get("A87") == "1" else "ні")
    print("Режим:", "вимкнено" if attrs.get("A89") == "1" else "опалення")
    print("На зв'язку:", "так" if attrs.get("online") == "1" else "ні")

input("Enter щоб закрити")

import getpass, hashlib, json, os, sys
from datetime import datetime
import requests

cfg_path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "config.json")
cfg = json.load(open(cfg_path, encoding="utf-8"))
base = cfg["base_url"].rstrip("/")

email = cfg.get("email") or os.environ.get("DEYE_EMAIL") or input("Email Deye Cloud: ").strip()
password = cfg.get("password") or os.environ.get("DEYE_PASSWORD") or getpass.getpass("Пароль Deye Cloud: ")


def post(path, body, token=None, params=None):
    headers = {"Content-Type": "application/json"}
    if token:
        headers["Authorization"] = "bearer " + token
    resp = requests.post(base + path, json=body, headers=headers, params=params, timeout=20)
    data = resp.json()
    if not data.get("success", False):
        sys.exit(f"Помилка {path}: {data.get('code')} {data.get('msg')}")
    return data


token = post("/account/token", {
    "appSecret": cfg["app_secret"],
    "email": email,
    "password": hashlib.sha256(password.encode()).hexdigest(),
}, params={"appId": cfg["app_id"]})["accessToken"]

stations = post("/station/list", {"page": 1, "size": 20}, token).get("stationList", [])
if not stations:
    sys.exit("Станцій не знайдено в акаунті")

for st in stations:
    d = post("/station/latest", {"stationId": st["id"]}, token)
    print(f"=== {st.get('name')} ===")
    print("Батарея %:", d.get("batterySOC"))
    print("Батарея Вт:", d.get("batteryPower"))
    print("Сонце Вт:", d.get("generationPower"))
    print("Споживання Вт:", d.get("consumptionPower"))
    grid = d.get("gridPower")
    print("Мережа Вт:", grid if grid is not None else d.get("wirePower"))
    ts = d.get("lastUpdateTime")
    print("Оновлено:", datetime.fromtimestamp(ts).strftime("%d.%m.%Y %H:%M") if ts else None)

input("Enter щоб закрити")

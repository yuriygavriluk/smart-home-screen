from pysolarmanv5 import PySolarmanV5
m = PySolarmanV5("192.168.1.10", 1234567890, port=8899, mb_slave_id=1)
r = lambda a: m.read_holding_registers(a, 1)[0]
s = lambda v: v - 65536 if v > 32767 else v
print("Батарея %:", r(184))
print("Батарея В:", r(183) / 100)
print("Батарея Вт:", s(r(190)))
print("Сонце Вт:", r(186) + r(187))
print("Споживання Вт:", s(r(178)))
print("Мережа Вт:", s(r(169)))
input("Enter щоб закрити")

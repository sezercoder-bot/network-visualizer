# Network Visualizer

[MIT License](LICENSE) · Türkçe / English

Python 3.10+ ve Qt 6 ile yerel CSV trafik özetini görüntüle. Örnek dosya kurgu ölçümler içerir. Listeden bir protokol seç veya **Open CSV** ile kendi özetini aç.

View an offline CSV export by protocol. The sample opens automatically. Gold marks the highest interval. The chart groups readings into at most 60 time buckets and preserves gaps.

```sh
python -m pip install -r requirements.txt
python viewer.py
```

[Örnek / Sample](traffic.csv) · `second` is the integer offset in a one-day recording, starting at 0. `protocol` is an ASCII alphanumeric label up to 16 characters. `bytes` is the recorded size. Multiple records in a bucket are added together.

Örnekte ICMP filtresi iki adet 64 baytlık kayıt gösterir. Kontrol toplamı 128 bayttır. Toplam ve tepe değerleri seçili protokole göre yenilenir.

## Testler / Tests

Önce PySide6 kur. / Install PySide6 first.

```sh
python3 -m unittest -v
```

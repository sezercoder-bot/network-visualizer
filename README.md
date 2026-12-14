# Network Visualizer

[MIT License](LICENSE) · Türkçe / English

C++17 ve Qt 6 ile yerel CSV trafik özetini görüntüle. Örnek dosya kurgu ölçümler içerir. Listeden bir protokol seç veya **Open CSV** ile kendi özetini aç.

View an offline CSV export by protocol. The sample opens automatically. Gold marks the highest interval. The chart groups readings into at most 60 time buckets and preserves gaps.

## C++ / Qt 6

Debian için g++, make, pkg-config ve qt6-base-dev gerekir. Grafikte bir sütunun üzerine gelerek zaman aralığını ve bayt sayısını gör. **Save PNG** seçili görünümü kaydeder.

Build from the project root with Qt 6 Widgets development headers and pkg-config. Hover for interval details. The native reader accepts plain, unquoted fields in the sample format. Use the Python version for quoted CSV.

~~~sh
make
make test
./traffic-viewer traffic.csv
~~~

## Python seçeneği / Python alternative (3.10+)

```sh
python -m pip install -r requirements.txt
python viewer.py
```

[Örnek / Sample](traffic.csv) · `second` is the integer offset in a one-day recording, starting at 0. `protocol` is an ASCII alphanumeric label up to 16 characters. `bytes` is the recorded size. Multiple records in a bucket are added together.

Örnekte ICMP filtresi iki adet 64 baytlık kayıt gösterir. Kontrol toplamı 128 bayttır. Toplam ve tepe değerleri seçili protokole göre yenilenir.

## Python testleri / Python tests

Önce PySide6 kur. / Install PySide6 first.

```sh
python3 -m unittest -v
```

## Testler / Tests

Önce PySide6 kur. / Install PySide6 first.

```sh
python3 -m unittest -v
```

### Grafik verisini kaydet / Save CSV

**Save CSV** düğmesi seçili filtredeki sütunları kaydeder. Örnek dosyada ICMP seçildiğinde 4. ve 8. saniyede 64 bayt görürsün. Kaynak dosyadan farklı bir ad seç.

The export preserves zero buckets. Each row gives the inclusive start, exclusive end, protocol (* for all) and bytes. The final interval ends at the recording boundary. This is an aggregated table for analysis, distinct from the three-column input format.

## Yoğun zaman aralığı / Peak interval

~~~sh
node bursts.mjs traffic.csv 3
node --test bursts.test.mjs
~~~

Node.js 20+ ile en yoğun üç saniyeyi ve bu aralıkta her protokolün taşıdığı bayt sayısını hesapla. İlk ve son saniye dahildir. Dosyada bulunmayan saniyeler ayrıca sayılır.

The offline CLI reads simple unquoted sample CSV. It combines duplicate timestamps, sorts by second, treats absent buckets as zero recorded bytes and selects the earliest tie. A missing bucket could also represent missing telemetry. The window is capped to the observed time range.

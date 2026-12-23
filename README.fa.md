# Securitor — محیط امن جهانی اسناد و ارتباطات

برنامه‌ی چندسکویی با تمرکز بر حریم خصوصی، مبتنی بر C++17، Qt 6، Qt Quick/QML و CMake.

## وضعیت
پیاده‌سازی و راستی‌آزمایی روی لینوکس در حال پیشرفت است؛ وضعیت مبتنی بر شواهد در `.circular/` ثبت شده است.
قابلیت‌های پیاده‌سازی‌نشده در رابط کاربری صراحتاً ناموجود نمایش داده می‌شوند و هرگز جعل نمی‌شوند.

## وابستگی‌ها
- **SQLite** (الزامی) — ذخیره‌سازی گاوصندوق رمزنگاری‌شده، تنظیمات و فایل‌های اخیر (`SQLite::SQLite3`).
- **BENC** (`ArdeshirV/benc`، **libbenc 2.1.11**، برچسب انتشار `v2.1.11`، کامیت `832b38b`) — رمزنگاری محتوا (حالت گذرواژه، FIPS 203 ML-KEM-512/768/1024، قالب کانتینر **v8** (جریانی) + رمزگشایی قدیمی v7/v6). **اختیاری در زمان ساخت**: بدون `BENC_PREFIX`/`BENC_ROOT` ساخت موفق است و رمزنگاری ناموجود گزارش می‌شود (رمزنگاری جایگزین استفاده نمی‌شود). کانتینرهای قدیمی Kyber نسخه‌ی v5/v6 به‌عنوان پشتیبانی‌نشده رد می‌شوند؛ باید با BENC 2.1.11 دوباره رمزنگاری شوند.
- **libsecnet** (`ArdeshirV/secnet`، **v1.1.8**، کامیت `37d3183`) — شبکه. **اختیاری در زمان ساخت**: با `SECNET_PREFIX`/`SECNET_ROOT`، Securitor کتابخانه‌های OpenSSL و libsecnet را لینک می‌کند و انتقال TLS 1.3 (نشست، پیام‌های قاب‌بندی‌شده، انتقال فایل همگام و ناهمگام با پیشرفت/توقف/ادامه/لغو، انتقال IPv4/IPv6، discovery دوپشته IPv4/IPv6، relay احراز هویت‌شده، pinning گواهی) را فعال می‌کند. بدون آن، شبکه ناموجود گزارش می‌شود.

اصلاح مخازن وابستگی از این مخزن مجاز نیست. `docs/REPOSITORY_ISOLATION.md` را ببینید.

## ساخت (لینوکس)
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build build -j
ctest --test-dir build --output-on-failure
QT_QPA_PLATFORM=offscreen ./build/securitor --smoke
```
ابزارهای Qt 6.12 (مانند `rcc`) و باینری‌های تست در صورت نبود Qt سیستمی به `LD_LIBRARY_PATH=<Qt prefix>/lib` نیاز دارند؛ `controller_unit` با `QT_QPA_PLATFORM=offscreen` اجرا می‌شود (توسط CTest تنظیم می‌شود).

یکپارچه‌سازی اختیاری BENC 2.1.11 (رمزنگاری واقعی محتوا + ML-KEM):
```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DBENC_PREFIX=/path/to/benc-2.1.11/install
```
`BENC_PREFIX` پیشوند نصب بسته‌ی CMake کتابخانه‌ی BENC 2.1.11 است (`benc::benc`)؛ `find_package(benc 2.1.11 CONFIG)` الزامی است. جایگزین: `BENC_ROOT` به یک خروجی نسخه‌ی 2.x اشاره کند (`libbenc/include/benc/benc.h`، `libbenc/dist/native/libbenc.a`) و اگر `BENC_VERSION_MAJOR` برابر 2 نباشد رد می‌شود. بدون BENC، `BencAdapter` وضعیت `Unavailable` گزارش می‌کند و رمزنگاری خطا برمی‌گرداند. BENC 2.1.11 را از خروجی `git archive HEAD` فقط‌خواندنی در یک پیشوند موقت بسازید؛ هرگز داخل مخزن وابستگی build نکنید.

یکپارچه‌سازی اختیاری libsecnet (نیازمند OpenSSL 3.x):
```sh
# بسته‌ی CMake نصب‌شده‌ی libsecnet (secnet::secnet)
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="/path/to/Qt/6.12.1/gcc_64;/path/to/secnet-1.1.8/install" \
  -DSECNET_PREFIX=/path/to/secnet-1.1.8/install
# یا مسیر checkout قدیمی
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DSECNET_ROOT=/path/to/readonly/secnet \
  -DSECNET_LIBRARY=/path/to/secnet/build/libsecnet.a
```
`secnet::secnet` وابستگی OpenSSL خود را منتقل می‌کند؛ حالت جایگزین OpenSSL SSL/Crypto را صریحاً لینک می‌کند. ساخت‌های فعال تست `secnet_transport` را اضافه می‌کنند (TLS 1.3 loopback، پیام و فایل، discovery، relay احراز هویت‌شده، رد secret اشتباه و رد fingerprint نامطابق).

API آداپتور BENC (`src/infrastructure/benc_adapter.*`): `capabilities()` (شامل `mlkemAvailable`)، `encryptMemory`، `decryptMemory`، `encryptString`، `decryptString`، `containerInfo` (گزارش نسخه‌ی کانتینر، حالت، مجموعه‌پارامتر ML-KEM)، `mlkemGenerateKeyPair`، `encryptMemoryHybrid`، `decryptMemoryHybrid`، `parseMlkemKey`، `encodeMlkemKey`.

## بسته‌بندی لینوکس
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64
cmake --build build -j
cd build && cpack        # ساخت securitor-<ver>-Linux.tar.gz و .deb (روی سیستم‌های Debian-مانند)
```
گزینه‌ی بسته‌ی خودکفا (Qt runtime، ماژول‌های QML و pluginها را همراه می‌کند؛ بدون Qt روی `LD_LIBRARY_PATH` اجرا می‌شود):
```sh
cmake -S . -B build-bundle -DCMAKE_PREFIX_PATH=/path/to/Qt/6.12.1/gcc_64 \
  -DBENC_PREFIX=/path/to/benc-2.1.11/install -DSECNET_PREFIX=/path/to/secnet-1.1.8/install \
  -DSECURITOR_BUNDLE_QT=ON
cmake --build build-bundle -j && cd build-bundle && cpack
```
بسته‌ها شامل `bin/securitor`، ورودی دسکتاپ (`share/applications/securitor.desktop`) و آیکون هستند. فایل `.deb` وابستگی‌های Qt 6 را فهرست می‌کند؛ Qt مطابق پیشوند build باید روی مقصد نصب باشد.

## تست‌ها
`ctest --test-dir build --output-on-failure` اجرا می‌کند:
- `core_unit` — تست‌های هسته‌ی بدون Qt (تنظیمات، ذخیره‌سازهای SQLite، جستجو، RTF، workspace، ClipboardGuard، logger، مجوزهای فایل، آداپتور BENC/ML-KEM در صورت لینک).
- `controller_unit` — تست‌های یکپارچگی `AppController` (گاوصندوق، keyring، اسناد، workspace، پیام‌رسانی/انتقال، تزریق خطا، مالکیت clipboard، auto-lock؛ نیازمند پلتفرم GUI؛ CTest مقدار `QT_QPA_PLATFORM=offscreen` را تنظیم می‌کند).
- `gui_smoke` — راه‌اندازی/خاتمه‌ی offscreen رابط Qt Quick.
- `secnet_transport` (در صورت لینک libsecnet) — TLS 1.3 loopback، fingerprint، انتقال پیام/فایل، discovery، احراز هویت relay، رد secret اشتباه و pin نامطابق.

راهنمای گردش‌کارها در `docs/USER_GUIDE.md` (گاوصندوق، ویرایشگر، workspace، رمزنگاری فایل، جفت‌سازی، پیام‌رسانی، انتقال فایل، بار مفید SMS).

## محدودیت‌های فعلی
- FIPS 203 ML-KEM یکپارچه شده است: API تولید کلید/حالت هیبریدی در `BencAdapter`، توابع `FileEncryption::encryptFileHybrid/decryptFileHybrid`، کنترلر `generateMlkemKeyFiles`/`encryptFileHybridTo`/`decryptFileHybridTo` و کنترل‌های تولید کلید PQ و رمزنگاری/رمزگشایی هیبریدی در صفحه فایل‌ها (فایل‌های کلید base64 با مجوز فقط مالک و رد بازنویسی). هیچ ادعای اعتبارسنجی FIPS 140/NIST وجود ندارد.
- فایل‌های بزرگ‌تر از 16 مگابایت در workspace رمزنگاری‌شده رد می‌شوند (کل گاوصندوق در یک snapshot رمزنگاری‌شده SQLite سریال می‌شود). رمزنگاری/رمزگشایی فایل (گذرواژه و هیبریدی) از استریم BENC v2.1 (کانتینر v8) با حافظه محدود و خروجی اتمیک استفاده می‌کند؛ سقف 64 مگابایتی حذف شد؛ کانتینرهای قدیمی v5/v6/v7 همچنان با API حافظه (سقف 64 مگابایت) رمزگشایی می‌شوند. انتقال فایل libsecnet فایل‌های بزرگ را استریم می‌کند (انتقال 100 مگابایتی loopback با حدود 20 مگابایت RAM آزمایش شد).
- بازیابی امن پس از کرش: پیش‌نویس‌های ذخیره‌نشده ویرایشگر به‌طور دوره‌ای داخل گاوصندوق رمزنگاری‌شده ذخیره می‌شوند (رکورد `recovery-draft` در snapshot مهرشده BENC؛ بدون فایل موقت متن ساده)؛ در بازگشایی، نوار «بازیابی/دورریختن» نمایش داده می‌شود و ذخیره سند پیش‌نویس را پاک می‌کند.
- فقط لینوکس ساخته و آزمایش شده است؛ ساخت/آزمایش بومی و بسته‌بندی ویندوز/اندروید/macOS/iOS پیاده‌سازی نشده‌اند (آداپتور ذخیره‌سازی Credential Manager ویندوز و Keychain اپل فقط در کد منبع وجود دارد).
- discovery و relay کتابخانه‌ی libsecnet فقط در loopback آزمایش شده‌اند؛ اعتبارسنجی واقعی LAN/WAN و دو دستگاه فیزیکی انجام نشده است.
- پل SMS ناقص است: رمزنگاری کانتینر متنی BENC (`.bct`) و قطعه‌بندی/بازسازی `SC1|` در کنترلر/رابط کاربری کار می‌کند (ارسال SMS سیستم‌عامل پیاده‌سازی نشده؛ قطعه‌ها دستی کپی می‌شوند و متن ساده در قطعه‌ها نیست)؛ مجوزها/انتقال SMS موبایل پیاده‌سازی نشده است.
- جفت‌سازی دستگاه با QR پیاده‌سازی شده است: بار مفید توکن یک‌بارمصرف کوتاه‌مدت (`SECURITOR-PAIR|v1|host|port|token|expiry` با اعتبار 120 ثانیه، بدون رمز طولانی‌مدت) که از طریق نشست TLS مبادله می‌شود، تأیید صریح طرف مقابل، جلوگیری از تکرار، ذخیره دستگاه‌های جفت‌شده در گاوصندوق رمزنگاری‌شده با امکان لغو، و کدگذاری/کدگشایی تصویر QR اختیاری با OpenCV (ورود دستی بار مفید بدون OpenCV نیز کار می‌کند). اعتبارسنجی فیزیکی دو دستگاه هنوز انجام نشده است.

## مجوز
Apache-2.0. فایل `LICENSE` را ببینید.

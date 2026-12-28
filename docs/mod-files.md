# `.mod`: как устроен файл модели, как его читать и что из него берётся

Эталон — **MapViewerCpp** (каталог `ЧТЕНИЕ_MOD/` в присланных исходниках и `ИСХОДНИКИ/src/formats.cpp`,
`rwformat.cpp`). Порт читает те же файлы игровым кодом RenderWare (`src/Game/Renderer/streaming.cpp`,
`src/RenderWare/plugin/matfx/rpmatfx.c`); ниже — что делает каждый шаг, где реализации расходятся и почему.

```
.mod  =  28-байтовый заголовок  +  DFF, первые N блоков по 0x800 которого зашифрованы TEA
DFF   =  RenderWare Clump: FrameList + GeometryList (геометрия, материалы) + Atomic
материал: STRUCT (флаги/цвет/textured) [+ TEXTURE] [+ PluginList: MatFX]
MatFX:  [u32 effectsType] [u32 type][данные] [u32 type][данные]
типы:   0 пусто, 1 bump, 2 env, 4 dual, 7 emissive, 8 настройки шейдера, 9 пять слоёв ландшафта, 10 словарь Generic
```

---

## 1. Контейнер и TEA

```
+0x00  u32 magic           0xAB921033  (иначе это уже DFF, файл не трогают)
+0x04  u32 declaredSize    длина полезных данных: DFF
+0x08  u32 numBlocks       сколько блоков по 0x800 в начале зашифровано
+0x0C  12 байт             читателем не используются
+0x1C  данные (declaredSize), первые numBlocks * 0x800 байт — шифр
```

TEA: **8 раундов**, `delta = 0x9E3779B9`, ключи `0x1A902F89 0xAB921033 0xE5921033 0x1A904AB3`, слова `v0/v1`
little-endian парами по 8 байт (эталон читает их `rd32`, порт — `memcpy` в `uint32`: на x86 это одно и то же).

Расшифровка (`streaming.cpp`, `DecryptModel`) слово в слово повторяет `formats.cpp`'s `decryptMod`:

```c
/* streaming.cpp */
const uint32 dataSize = MIN(header[1], size - MOD_HEADER_SIZE);   /* длина DFF, не длиннее файла */
const uint32 numBlocks = MIN(header[2], dataSize / MOD_BLOCK_SIZE);/* блоков не больше, чем помещается */
memmove(pBuffer, pBuffer + MOD_HEADER_SIZE, dataSize);            /* заголовок убирается */
memset(pBuffer + dataSize, 0, size - dataSize);                   /* хвост буфера обнуляется */

for (uint32 posn = 0; posn < numBlocks * MOD_BLOCK_SIZE; posn += 8)
{
    uint32 v[2];
    memcpy(v, pBuffer + posn, sizeof(v));
    uint32 sum = (uint32)MOD_TEA_DELTA * MOD_TEA_ROUNDS;          /* 8 * delta */
    for (int32 i = 0; i < MOD_TEA_ROUNDS; i++)
    {
        v[1] -= ((v[0] << 4) + key[2]) ^ (v[0] + sum) ^ ((v[0] >> 5) + key[3]);
        v[0] -= ((v[1] << 4) + key[0]) ^ (v[1] + sum) ^ ((v[1] >> 5) + key[1]);
        sum -= MOD_TEA_DELTA;
    }
    memcpy(pBuffer + posn, v, sizeof(v));
}
```

После расшифровки буфер — обычный DFF, первое слово `0x0014FF01` (чанк `Clump`).

Отличия от эталона — только в том, *куда* кладётся результат: эталон возвращает новый вектор длиной `dataSize`,
порт расшифровывает на месте и обнуляет остаток буфера (тот же DFF, плюс нули за ним, которые никто не читает).
Всё остальное — границы, зажимы, порядок раундов, ключи — совпадает побайтно, и это проверяется тестом
`port/linux/tests/mod_decrypt.cpp`: он гоняет **оба** читателя по десяти файлам (в том числе с завышенным
`declaredSize`, завышенным `numBlocks`, без магии, короче заголовка, с длиной не кратной блоку) и сравнивает байты.

## 2. DFF: чанки

Чанк RenderWare — 12 байт: `u32 type`, `u32 size`, `u32 version`, затем `size` байт тела. Вложенность:

```
Clump (0x10)
├─ Struct (0x01): счётчики — число атомиков, число кадров, число геометрий
├─ FrameList (0x0E) → Struct: матрицы кадров и индексы родителей
├─ GeometryList (0x0F)
│   └─ Geometry (0x0F)
│       ├─ Struct (0x01): flags, numTriangles, numVertices, numMorphTargets (+ 3 float surfaceProps при version < 0x34000)
│       ├─ [PrelitColours 0x03]  [TexCoords 0x06 …]
│       ├─ Triangles (0x05): numTriangles × 8 байт
│       ├─ MorphTarget (0x11) × numMorphTargets: сфера + флаги + вершины/нормали
│       ├─ MaterialList (0x08): Struct (число + индексы) + Material (0x07) …
│       └─ Extension (0x03 в версии 0x03xx…): плагины, в т.ч. BinMesh 0x50E
└─ Atomic (0x14): кадр + геометрия
```

Геометрия читается по флагам: `numTexCoordSets` лежит в битах 16–23 `flags`; если там 0 — то `TEXTURED2` даёт 2
набора, `TEXTURED` — 1 (порядок как в `RpGeometryCreate`). Прозрачный бит 24 — «native»: вершин и треугольников в
потоке нет, индексы лежат в плагине BinMesh. `prelit` — по 4 байта на вершину.

Треугольник — 8 байт: `u16 v0, v1, v2, matIndex`, то есть `idx = {w0>>16, w0&0xFFFF, w1>>16}`, материал —
`w1 & 0xFFFF`.

Плагин BinMesh (0x50E):

```
u32 flags, u32 numMeshes, u32 totalIndices
затем по мешам: { u32 numIndices, u32 matIndex, индексы[numIndices] }   (у native индексов в потоке нет)
```

Эталон разбирает всё это сам (`rwformat.cpp`) и потому вынужден защищаться: он пробует раскладку «как во флаге»,
потом насильно «не native» и «native», проверяет геометрию на правдоподобие (`plausibleGeometry`: конечные
координаты, размах < 20 000, ≥ 90 % индексов в диапазоне), выбрасывает треугольники с индексами вне диапазона.
Порту это не нужно: он читает тем же кодом, что и игра (`RpGeometryStreamRead`, `RpGeometryUnlock`), а тот и есть
эталон для самой игры — модели этих наборов в нём грузятся.

Что порт делает с расхождениями: ничего специального. Единственная «странность» экспортёра, которую он обходит, —
это `textured = 0` в материале (раздел 4).

## 3. Кадры и атомики

`FrameList`: `Struct` → `u32 count`, затем на каждый кадр 3 вектора (right, up, at), позиция и `int32 parent`.
`Atomic`: `Struct` → `frameIndex`, `geometryIndex`. Порт читает их игровым `RpClumpStreamRead` — менять нечего.

## 4. Материал

```
Material (0x07)
├─ Struct (0x01): int32 flags, RGBA color, int32 unused, int32 textured, float surfaceProps[3]
├─ [Texture (0x06)]  — только если textured != 0
└─ Extension (0x03): плагины, из них интересен MatFX (0x120)
```

`Texture` (`rwID_TEXTURE`):

```
Struct (0x01): u32 filterAddressing
String (0x02): имя файла текстуры ("tex.png" или "tex")
String (0x02): имя маски (обычно пусто)
Extension (0x03): анизотропия и прочее — пропускается
```

**Экспортёр пишет `textured = 0`** в материалах, у которых текстура объявлена в MatFX (это и есть весь ландшафт).
Поэтому:

* эталон (`materialStreamRead`) читает `textured` и, если он 0, `Texture` не ищет, а идёт сразу в плагины;
* порт читает так же (`RpMaterialStreamRead` игровой), а затем в плагине MatFX берёт имя и делает его текстурой
  материала — этим занимается `rpmatfx.c` с самого первого своего изменения («имя из любого места, где объявлено»).

## 5. MatFX: слово эффектов и два слота

```
MatFX (0x120):
  u32 effectsType            — пишется, но ни один читатель его не использует
  [u32 type][данные]         — слот 0
  [u32 type][данные]         — слот 1
```

Типы и их данные (эталон, `readMaterialMatFX`; порт, `ReadMatFXExtraEffects`):

| type | что это | данные |
|---|---|---|
| 0 | пусто | — |
| 1 | bump | `float coef`, `int has` [+TEXTURE], `int has` [+TEXTURE: normal map] |
| 2 | env | `float coef`, `int useFrameBufferAlpha`, `int has` [+TEXTURE] |
| 4 | dual | `int src`, `int dst`, `int has` [+TEXTURE] |
| 7 | emissive | `int has` [+TEXTURE] |
| 8 | настройки шейдера | 4 × u8, 2 × float, 1 × u8 (13 байт), текстуры нет |
| 9 | **пять слоёв ландшафта** | 5 × (`float param`, `int has` [+TEXTURE]) |
| 10 | **словарь Generic** | девять списков (раздел 6) |
| прочее | данных не описано | читатель останавливается и пишет номер в лог один раз |

`[+TEXTURE]` — это ровно то, что читает `_rpMatFXStreamReadTexture`: `int32 present`, и если он не 0 — чанк
`Texture`. Эталон делает то же самое вручную (`has = s.readI32(); if (has) findChunk(TEXTURE) + textureStreamRead`),
поэтому обе реализации идут по файлу одинаково.

**Где это стоит в коде и чем платим.** Ветка на слово эффектов живёт в начале `MatFXMaterialStreamRead`, а разбор —
в `ReadMatFXExtraEffects`. Это единственное место в файле, которое **не** совпадает с оригиналом побайтово: узлы ветки
выводят встраиваемый размер функции за окно 515…527, в котором `rpmatfx.lib`'s `rpmatfx.obj` её держит (см. длинный
комментарий над функцией — он теперь меряет SDK-плечо, а не функцию целиком). Плечо SDK (эффекты 0/1/2/4, тот же текст,
что и раньше) осталось нетронутым: чтобы вернуть оригинальные байты, достаточно удалить ветку и ничего больше.

**Какая текстура становится картинкой материала.** Эталон собирает кандидатов с приоритетом (меньше — важнее):
bump 30, dual 40, слои 50+i, env 70, emissive 80, normal map 90 — и берёт лучшего, если своего имени у материала нет.
Порт делает то же: `TakeMatFXEffectTexture` держит лучшего кандидата и в конце `MatFXPromoteTexture` ставит его
материалу, если у того до сих пор нет настоящей текстуры. Слои (type 9) порт не ранжирует: из них сразу собирается
готовая земля (`MatFXTerrainTexture`) и ставится материалу тем же `MatFXPromoteTexture`.

## 6. Словарь Generic (type 10)

Девять списков подряд, каждый — `u32 count`, затем `count` записей `[u32 length][length байт имени][значение]`:

| # | значения | размер записи |
|---|---|---|
| 0 | текстуры (`TEXTURE`-чанк после имени) | — |
| 1 | текстуры второго набора | — |
| 2 | float | 4 |
| 3 | vec2 | 8 |
| 4 | vec3 | 12 |
| 5 | vec4 | 16 |
| 6 | mat4 | 64 |
| 7 | строка (тоже с длиной) | — |
| 8 | int32 | 4 |

Имена несут смысл; порт берёт из них:

| имя | что с ним делает порт |
|---|---|
| `diffuseTex`, `albedoTex`, `baseColorTex`, `colorTex` | базовая текстура материала |
| `landscapeMapA/B/G/R`, `landscapeMask` | четыре слоя и маска — смешиваются в одну картинку (`docs/btx-textures.md`) |
| `layer0` | базовая текстура, если других нет |
| `albedoColor` (vec4) | цвет материала (0…1 → 0…255) |
| прочие | имя один раз пишется в лог (`matfx: a material's texture slot "…" isn't one this reader takes`) |

Эталон из того же словаря дополнительно читает `materialName`, `pbrTerrain` (у ландшафта альбедо берётся в порядке
`albedoTex` → `diffuseTex`), `pbrEmissive` + `emissionColor`/`emissionStrength`, `opacityMode` (1 — alpha test,
2 — blending), `isTwoSided`, `billboardMode`. Порт эти ключи **не** применяет: прозрачность у него решает альфа
текстуры (журнал `btx7`), а двусторонность и билборды — состояние материала в игровом рендере, отдельная работа.
Читаются они одинаково, разница только в том, что с ними делают дальше.

Слоты, которые эталон даже не загружает (`normalsTex`, `roughnessTex`, `metalnessTex`, `aoTex`, `reflectanceTex`,
`heightsTex`, `translucencyTex`, `interiorsTex`, `landMaskTex`), порт тоже не использует — они попадают в лог как
незнакомые имена.

## 7. Пять слоёв (type 9) — как они превращаются в землю

```
слот 0 → layerR  (красный канал маски)   float param (у ландшафта 1.5)
слот 1 → layerG  (зелёный)               1.0
слот 2 → layerB  (синий)                 1.0
слот 3 → layerA  (альфа; БАЗА)           1.0
слот 4 → маска                           1.0
```

Позиции фиксированы: пустой слот ничего не сдвигает. `param` — «сколько слой занимает в смешивании»; **ни одна**
из реализаций его не использует (эталон хранит и печатает по `MV_DBG_LAYERS`).

Порт (`ReadMatFXLayerMaterial`) читает пять пар и отдаёт их в тот же `MatFXTerrainTexture(slot3, slot2, slot1,
slot0, slot4)`, что и словарный путь: получается одна текстура, которую материал и рисует. Если смешать нечем
(нет маски или архивов) — материал получает базовый слой (slot 3), а если пуст и он — первый непустой.

Те же пять слоёв у других моделей лежат в словаре под именами `landscapeMapR/G/B/A` + `landscapeMask` — эталон
проверял это на моделях, где есть оба пути, и порядок у них одинаковый (R, G, B, A, маска).

## 8. Имена текстур

* В материале — как написал художник (`T_lnd_SandRocky_A_M`), в архивах — строчными (`t_lnd_sandrocky_a_m`),
  часто без расширения. Порт приводит к нижнему регистру и отбрасывает `.png`/`.tga` при поиске
  (`CTxdStore::FindArchiveTexture`), эталон делает то же (`stripExt` у словаря и слоёв, `toLower`).
* Имени может не быть вовсе: тогда у эталона работает подбор по имени модели, у порта — «нет текстуры» и строка в
  лог `btx: no texture named … in the archives`.

## 9. Порядок, в котором берётся картинка материала

1. Материал с `textured != 0` и `TEXTURE`-чанком — имя из него.
2. MatFX type 10 (словарь): `diffuseTex` → `albedoTex` → `baseColorTex`/`colorTex` → первый непустой слот →
   второй набор. (Эталон для материала с `materialName` = `pbrTerrain` ставит `albedoTex` вперёд; порт порядок не
   меняет — у ландшафта оба имени всё равно уходят в смешивание слоёв, а не в одиночную картинку.)
3. `landscapeMapA` (+ остальные четыре) — если текстуры ещё нет.
4. MatFX type 9: пять слоёв → смешанная картинка (или базовый слой).
5. Лучший из текстурных эффектов (bump 30, dual 40, env 70, emissive 80, normal 90).
6. Если ничего не нашлось — остаётся то, что было в чанке материала (у экспортёра обычно пусто → чекер).

Порт идёт по этому же списку: `ReadGenericMaterial` → `MatFXTerrainTexture` → `MatFXPromoteTexture` →
`TakeMatFXEffectTexture`'s лучший.

## 10. Как убедиться, что читается правильно

1. **Контейнер** — тест: `ctest -R mod_decrypt` (или `/tmp/portcfg/mod_decrypt_test`). Он держит рядом два
   читателя — `streaming.cpp`'s `DecryptModel` и эталонный `decryptMod` из `formats.cpp` — и сравнивает байты на
   десяти видах файла.
2. **Матриал и слоты** — утилитой эталона: `mod_read модель.mod` печатает геометрию, материал, все пять слотов с
   `param` и откуда взято имя (`--brief` — по папке).
3. **Текстуры** — `btx_read файл.btx` (см. `docs/btx-textures.md`).
4. **В игре** — строки лога: `btx: no texture named …` (имени нет в архивах), `matfx: a material's texture slot "…"`
   (слот, которого читатель не знает), `matfx: a material's effect N has no reader here` (тип эффекта без данных).

Так выглядит правильный разбор настоящего ландшафта (`ЧТЕНИЕ_MOD/README.md`):

```
=== sm_lnd_grl_79.mod (44936 байт)
  .mod: magic 0xAB921033, заявленный размер 44908, блоков TEA 10 (по 0x800 байт)
  геометрия: вершин 904, треугольников 644, частей 1, материалов 1
  материал 0:
    текстура t_beachsanda                 (откуда: matfx:слоты 0..3 -> R/G/B/A + маска)
    MatFX type 9 (слоты по порядку в файле):
    R      t_nn_grass_a                 param 1.500
    G      t_lnd_grassgreen_a_s         param 1.000
    B      t_lnd_sandrocky_a_m          param 1.000
    A      t_beachsanda                 param 1.000
    маска t_lnd_m_grl_1091              param 1.000
```

## 11. Чеклист «.mod разобран верно»

* магия `0xAB921033` → данные сдвинуты на 28 байт, `declaredSize` и `numBlocks` зажаты по файлу, расшифровано
  ровно `numBlocks * 0x800` байт, остальное — как есть;
* после расшифровки первое слово — `0x0014FF01`;
* материал с `textured = 0` не считается «без текстуры»: имя берётся из MatFX;
* прочитаны оба слота MatFX: типы 0/1/2/4/7/8/9/10, у каждого — свои данные, текстура за словом `present`;
* словарь Generic: девять списков, имена с длиной, `albedoColor` — в цвет материала;
* пять слотов type 9 — строго по позициям, `param` не влияет на смешивание;
* имена в нижнем регистре и без расширения;
* смешивание слоёв по маске — `docs/btx-textures.md`.

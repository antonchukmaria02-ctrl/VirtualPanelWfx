# VirtualPanel WFX

VirtualPanel WFX - portable WFX-плагін для Total Commander. Він створює віртуальну панель із категоріями та записами-посиланнями на реальні файли або папки. Користувач бачить ці записи як звичайні файли, але фізично вони залишаються на своїх місцях.

## Можливості

- Віртуальні категорії: `Favorites`, `Documents`, `Projects`, `Tools`, `Temporary`.
- Службові папки: `_All`, `_Missing`, `_Recent`, `_Tags`.
- Команда `_AddLink` для додавання посилання через WinAPI-діалог.
- Демонстраційні файли різних типів у `demo_files`: `.txt`, `.rtf`, `.csv`, `.json`, `.html`, `.cpp`, `.ini`, `.ps1`, а також приклад папки.
- Відкриття реального `targetPath` через `Enter`.
- Додавання посилання через `F5` з реальної панелі у віртуальну категорію.
- Копіювання з VirtualPanel назовні через `F5`: копіюється реальний файл.
- Видалення видаляє тільки запис із `links.json`, не реальний файл.
- `Shift+F6` змінює тільки `displayName`.
- `Alt+Enter` / Properties відкриває діалог редагування `displayName`, `targetPath`, опису, тегів і `readonly`.
- Пошук за тегами через `_Tags`.
- Portable-зберігання даних поруч із `.wfx64`.

## Збірка

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release
```

Вихідний файл для x64: `VirtualPanel.wfx64`.

## Підключення

1. У Total Commander відкрийте `Configuration -> Options -> Plugins -> File system plugins (.WFX)`.
2. Натисніть `Add`.
3. Виберіть `dist\VirtualPanel.wfx64`.
4. Перейдіть у плагін командою:

```text
cd \\\VirtualPanel
```

## Дані

Якщо підключено `dist\VirtualPanel.wfx64`, активні дані тут:

- `dist\plugin_data\links.json` - записи-посилання.
- `dist\plugin_data\config.json` - категорії та налаштування.
- `dist\plugin_data\logs\virtual_panel.log` - лог.
- `dist\plugin_data\links.backup.json` - резервна копія перед збереженням.

## Як додати посилання

Спосіб 1: відкрийте категорію, наприклад `Favorites`, і скопіюйте туди реальний файл через `F5`. Плагін не копіює файл у свою папку, а створює запис у `links.json`.

Спосіб 2: у корені відкрийте `_AddLink`. У діалозі виберіть файл або папку, категорію, назву, опис і теги.

## Як редагувати запис

Виділіть запис і натисніть `Alt+Enter`. У діалозі можна змінити:

- `displayName`;
- `targetPath`;
- опис;
- теги;
- `readonly`.

## Обмеження

- Рекурсивне копіювання папок вимкнене за замовчуванням.
- `_All`, `_Missing`, `_Recent`, `_Tags` є службовими папками.
- У тестових даних є навмисний missing-запис `missing_manual.pdf`, щоб показати роботу `_Missing`.
- Формати файлів не обмежуються плагіном: відкриття залежить від асоціацій Windows.

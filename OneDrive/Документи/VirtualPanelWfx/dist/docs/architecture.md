# Архітектура

## Модулі

- `plugin.cpp` - WFX API-адаптер Total Commander.
- `VirtualFileSystem` - логіка віртуальних шляхів, категорій, службових папок і операцій.
- `LinkEntry` - модель запису-посилання.
- `LinkStorage` - читання, запис, backup і атомарне збереження `links.json`.
- `Config` - робота з `config.json`.
- `PathResolver` - portable-шляхи від директорії `.wfx64`.
- `FileOperations` - відкриття і копіювання реальних файлів.
- `Logger` - лог у `plugin_data/logs/virtual_panel.log`.
- `dialogs/AddLinkDialog` - WinAPI-діалоги додавання та редагування.

## Віртуальні шляхи

- `\` - корінь.
- `\Documents` - категорія.
- `\Documents\README.md` - запис.
- `\_All` - усі записи.
- `\_Missing` - записи з відсутнім `targetPath`.
- `\_Recent` - нещодавно відкриті записи.
- `\_Tags` - список тегів.
- `\_Tags\docs` - записи з тегом `docs`.
- `\_AddLink` - командний файл для відкриття діалогу додавання.

## links.json

```json
{
  "version": 1,
  "entries": [
    {
      "id": "sample-doc-note",
      "displayName": "sample_note.txt",
      "targetPath": ".\\sample_note.txt",
      "category": "Documents",
      "type": "file",
      "createdAt": "2026-05-19T12:00:00",
      "lastAccessAt": "",
      "description": "Plain text file",
      "tags": ["test", "text"],
      "readonly": false,
      "missing": false
    }
  ]
}
```

## Основні алгоритми

### Відкриття

`FsExecuteFileW` знаходить `LinkEntry`, перетворює `targetPath` у реальний шлях і викликає `ShellExecuteW`. Після успіху оновлюється `lastAccessAt`.

### Додавання через F5

`FsPutFileW` не копіює файл у плагін. Він створює запис із `targetPath`, що вказує на реальний файл.

### Копіювання назовні

`FsGetFileW` бере `targetPath` із запису та копіює реальний файл у вибрану папку.

### Видалення

`FsDeleteFileW` видаляє тільки запис із `links.json`. Якщо `readonly=true`, операція блокується. Порожні категорії видаляються через `FsRemoveDirW` або fallback у `FsDeleteFileW`.

### Редагування

Properties (`Alt+Enter`) відкриває WinAPI-діалог. Після підтвердження змінюються `displayName`, `targetPath`, опис, теги і `readonly`.


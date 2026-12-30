# BeamNG Mod Manager for PS5

<p align="center">
  <img src="assets/banner.svg" alt="BeamNG Mod Manager for PS5" width="100%">
</p>

<p align="center">
  <img src="assets/logo.svg" alt="BeamNG Mod Manager logo" width="120">
</p>

[Русский](#русский) · [English](#english)

A homebrew mod manager for **BeamNG.drive on PlayStation 5**. It combines a PS5 payload, a web interface, and automatic mod-folder mounting while the game is running.

## English

### Features

- Install mods by uploading `.zip` archives from a phone, computer, or PS5 browser.
- Enable, disable, and delete installed mods.
- View the mod list and filter it by status.
- Switch the interface between Russian and English.
- Automatically detect BeamNG.drive and mount the managed mods folder into the game's mod directory.
- Install a BeamNG Mod Manager tile in the PS5 Media section.

### Requirements

- A PS5 environment capable of running homebrew ELF payloads.
- Payload Manager or another compatible payload loader.
- A phone or computer on the same local network as the PS5, with a web browser.

### Installation

1. Download **`beamng_manager.elf`** from the [latest GitHub Release](https://github.com/TEDRED323/BeamNG-Mod-Manager-PS5/releases).
2. Send the ELF to your PS5 using Payload Manager.
3. Run the payload.
4. Find the PS5's local IP address in the notification, then open:

   `http://PS5-IP:8642`

   Replace `PS5-IP` with your console's actual local IP address.

### Managing mods

**Using the web interface**

1. Open the manager in your browser.
2. Select **Add ZIP** and choose one or more mod archives.
3. Use the controls beside each mod to enable, disable, or delete it.

**Copying mods manually**

Copy mod ZIP files to:

`/data/beamng/mods`

Disabled mods are stored in:

`/data/beamng/disabled`

After copying files manually, press **Refresh list** in the web interface.

### How it works

The payload starts a web server on port **8642** and monitors the BeamNG.drive process. When the game starts, the payload locates its sandbox and mounts the manager's mods directory into the game's mod directory. The mount is removed after the game exits.

Changes to the mod list should be made before launching the game. Restart BeamNG.drive for changes to take effect.

### Network and safety

- The web interface is intended for use on your trusted local network.
- Do not expose port **8642** to the public internet or forward it on your router.
- Only upload ZIP files from sources you trust.

### Troubleshooting

- **The page does not open:** make sure the payload is running, your device is on the same network as the PS5, and you are using the correct IP address with port `8642`.
- **The mod list is empty:** check that ZIP files are in `/data/beamng/mods`, then refresh the list.
- **Mods do not appear in the game:** close and restart BeamNG.drive after changing mods. Check that the payload reports that the mods folder was mounted.
- **The payload reports that the game folder was not found:** make sure BeamNG.drive has been launched and try again.

### Build

This project uses the **PS5 Payload SDK**. With the SDK installed and `PS5_PAYLOAD_SDK` pointing to its location, run:

```sh
make
```

The build produces `beamng_manager.elf`.

---

## Русский

Менеджер модов для **BeamNG.drive на PlayStation 5**. Проект объединяет ELF-пейлоад, веб-интерфейс и автоматическое подключение папки модов к игре.

### Возможности

- Установка модов из ZIP-архивов через браузер телефона, компьютера или PS5.
- Включение, отключение и удаление модов.
- Просмотр списка модов и фильтрация по статусу.
- Переключение интерфейса между русским и английским языками.
- Автоматическое обнаружение BeamNG.drive и подключение папки модов к директории игры.
- Установка плитки BeamNG Mod Manager в разделе Media на PS5.

### Что потребуется

- PS5 с возможностью запуска homebrew ELF-пейлоадов.
- Payload Manager или другой совместимый загрузчик пейлоадов.
- Телефон или компьютер с браузером в той же локальной сети, что и PS5.

### Установка

1. Скачайте **`beamng_manager.elf`** из [последнего релиза на GitHub](https://github.com/TEDRED323/BeamNG-Mod-Manager-PS5/releases).
2. Отправьте ELF на PS5 через Payload Manager.
3. Запустите пейлоад.
4. В уведомлении появится локальный IP-адрес PS5. Откройте в браузере:

   `http://IP-АДРЕС-PS5:8642`

   Вместо `IP-АДРЕС-PS5` укажите фактический IP вашей консоли.

### Управление модами

**Через веб-интерфейс**

1. Откройте менеджер в браузере.
2. Нажмите **Добавить ZIP** и выберите один или несколько архивов модов.
3. Используйте кнопки рядом с модами, чтобы включать, отключать или удалять их.

**Ручное копирование**

Скопируйте ZIP-файлы модов в папку:

`/data/beamng/mods`

Отключённые моды хранятся отдельно:

`/data/beamng/disabled`

После ручного копирования нажмите **Обновить список** в веб-интерфейсе.

### Как это работает

Пейлоад запускает веб-сервер на порту **8642** и отслеживает процесс BeamNG.drive. При запуске игры он находит её sandbox и подключает папку модов менеджера к директории модов игры. После закрытия игры подключение снимается.

Изменяйте список модов до запуска игры. Чтобы изменения вступили в силу, перезапустите BeamNG.drive.

### Сеть и безопасность

- Веб-интерфейс предназначен для использования в доверенной локальной сети.
- Не открывайте порт **8642** для публичного доступа в интернет и не настраивайте его проброс на роутере.
- Загружайте только ZIP-архивы из источников, которым доверяете.

### Решение проблем

- **Страница не открывается:** проверьте, что пейлоад запущен, устройство подключено к той же сети, что и PS5, а IP-адрес указан правильно вместе с портом `8642`.
- **Список модов пуст:** проверьте наличие ZIP-файлов в `/data/beamng/mods` и нажмите «Обновить список».
- **Моды не появились в игре:** после изменения списка закройте и заново запустите BeamNG.drive. Проверьте уведомление пейлоада о подключении папки модов.
- **Пейлоад не нашёл папку игры:** убедитесь, что BeamNG.drive запущена, и попробуйте снова.

### Сборка

Для сборки требуется **PS5 Payload SDK**. Установите SDK и укажите путь к нему в переменной `PS5_PAYLOAD_SDK`, затем выполните:

```sh
make
```

В результате будет создан файл `beamng_manager.elf`.

---

## Credits

Created by [TEDRED323](https://github.com/TEDRED323).

[Report a bug](https://github.com/TEDRED323/BeamNG-Mod-Manager-PS5/issues) · [Releases](https://github.com/TEDRED323/BeamNG-Mod-Manager-PS5/releases)

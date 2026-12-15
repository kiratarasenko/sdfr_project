# sdfr

Программный рендерер параметрической модели здания на C11 и NASM: raymarching
по полям расстояний (SDF) на CPU. Версия 0.9.0, в разработке.

## Сборка и запуск

Требуется x86-64 Linux или WSL 2, процессор с AVX2 и FMA.
Команды выполняются из корня репозитория.

```sh
sudo apt install -y build-essential nasm
make
./sdfr help
./sdfr render --floors 9 --roof hip --balconies 3 -o house.png
./sdfr check
./sdfr bench
./sdfr presets
./sdfr anim --frames 30
```

- `./sdfr help` — список команд и параметров.
- `./sdfr render --floors 9 --roof hip --balconies 3 -o house.png` — файл `house.png`.
- `./sdfr check` — строки `OK` и итог `Все проверки пройдены.`.
- `./sdfr bench` — время C и ASM, ускорение, сверка кадров, 0 обращений к куче.
- `./sdfr presets` — список пресетов.
- `./sdfr anim --frames 30` — кадры в каталоге `frames/`.

Окно SDL2: `sudo apt install -y libsdl2-dev && make clean && make SDL=1 && ./sdfr view`.

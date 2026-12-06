# sdfr

Программный рендерер параметрической модели здания на C11 и NASM: raymarching
по полям расстояний (SDF) на CPU. Версия 0.4.0, в разработке.

## Сборка и запуск

Требуется x86-64 Linux или WSL 2.
Команды выполняются из корня репозитория.

```sh
sudo apt install -y build-essential
make
./sdfr help
./sdfr render --floors 9 --roof hip --balconies 3 -o house.ppm
```

- `./sdfr help` — список команд и параметров.
- `./sdfr render --floors 9 --roof hip --balconies 3 -o house.ppm` — файл `house.ppm`.

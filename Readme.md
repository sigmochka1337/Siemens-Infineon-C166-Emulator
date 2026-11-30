# Сборка

```bash
cmake -E remove_directory ./build &&
cmake -S ./ -B ./build -G Ninja &&
cmake --build ./build
```

# Запуск

Формат прошивки задаётся параметром `--format`. По умолчанию используется Intel HEX.

```bash
./build/c166 examples/simple/hex.H86
./build/c166 --format intelhex examples/simple/hex.H86
./build/c166 --format rawbinary firmware.bin
```

Байты Raw Binary загружаются последовательно с физического адреса `0x000000`.

# Готовые примеры

В папке `examples/` содержаться скомпилированные сценарии.

- `source.c` - исходный код
- `listing.m66` - листинг компиляции. Здесь можно увидеть по каким адресам расположены функции.
- `hex.H86` - файл прошивки в формате Intel HEX.

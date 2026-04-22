# PhysX Billiards Lab

Нативная реализация лабораторной работы на `C++`, `PhysX`, `GLFW` и `OpenGL`.

## Возможности

- стол с 6 лузами;
- 15 шаров в пирамиде и биток;
- управление направлением и силой удара;
- отдельный визуализируемый кий;
- удаление шаров при попадании в лузу;
- победа при забитии всех шаров, кроме битка;
- поражение при забитии битка;
- рестарт сцены без пересоздания окна.

## Зависимости

- `CMake` 3.20+
- `Ninja` или другой генератор CMake
- `GLFW 3`
- `OpenGL`
- `PhysX 5.x`
- `GLM` опционально

## Сборка локально

Если `PhysX` установлен как пакет с `PhysXConfig.cmake`:

```bash
cmake --preset debug -DPHYSX_ROOT=/path/to/PhysX
cmake --build --preset debug
```

Если пакетная конфигурация недоступна, можно указать include и библиотеки вручную:

```bash
cmake --preset debug \
  -DPHYSX_INCLUDE_DIR=/path/to/PhysX/include \
  -DPHYSX_LIBRARIES="/path/to/libPhysXExtensions_static_64.a;/path/to/libPhysX_static_64.a;/path/to/libPhysXCommon_static_64.a;/path/to/libPhysXFoundation_static_64.a"
cmake --build --preset debug
```

## Запуск

```bash
./build/debug/physx_billiards
```

## Сборка через Docker

`Dockerfile` сам:

- ставит toolchain и OpenGL/GLFW dev-пакеты;
- клонирует официальный `NVIDIA-Omniverse/PhysX`;
- отключает `PhysX snippets` в preset `linux-gcc-cpu-only`;
- собирает только нужные PhysX-библиотеки: `PhysXFoundation`, `PhysXCommon`, `PhysX`, `PhysXExtensions`;
- собирает приложение и кладет бинарник в runtime image.

Сборка образа:

```bash
docker build -t physx-billiards .
```

При необходимости можно зафиксировать другой ref PhysX:

```bash
docker build \
  --build-arg PHYSX_REF=107.3-physx-5.6.1 \
  -t physx-billiards .
```

### Запуск Docker на Linux с X11

Разрешить контейнеру доступ к X-серверу:

```bash
xhost +local:docker
```

Запуск приложения:

```bash
docker run --rm \
  -e DISPLAY=$DISPLAY \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  physx-billiards
```

После завершения можно закрыть доступ:

```bash
xhost -local:docker
```

Если в системе есть `/dev/dri` и нужен hardware OpenGL, можно добавить:

```bash
docker run --rm \
  -e DISPLAY=$DISPLAY \
  -v /tmp/.X11-unix:/tmp/.X11-unix \
  --device /dev/dri \
  physx-billiards
```

Если `/dev/dri` отсутствует, этот флаг использовать не нужно.

## Управление

- `Left` / `Right` : угол удара
- `Up` / `Down` : сила удара
- `Space` : удар
- `R` : перезапуск сцены
- `Esc` : выход

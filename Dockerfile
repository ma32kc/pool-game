FROM ubuntu:24.04 AS builder

ARG DEBIAN_FRONTEND=noninteractive
ARG PHYSX_REPO=https://github.com/NVIDIA-Omniverse/PhysX.git
ARG PHYSX_REF=107.3-physx-5.6.1

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    ca-certificates \
    cmake \
    curl \
    git \
    libgl1-mesa-dev \
    libglu1-mesa-dev \
    libglfw3-dev \
    ninja-build \
    pkg-config \
    python3 \
    xorg-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /opt
RUN git clone --depth 1 --branch "${PHYSX_REF}" "${PHYSX_REPO}" PhysX

WORKDIR /opt/PhysX/physx
RUN sed -i 's/name=\"PX_BUILDSNIPPETS\" value=\"True\"/name=\"PX_BUILDSNIPPETS\" value=\"False\"/' buildtools/presets/public/linux-gcc-cpu-only.xml
RUN ./generate_projects.sh linux-gcc-cpu-only
RUN cmake --build compiler/linux-gcc-cpu-only-release --config release --parallel \
    --target PhysXFoundation PhysXCommon PhysX PhysXExtensions

WORKDIR /workspace
COPY . .

RUN cmake -S . -B build -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DPH_LABS_ENABLE_PVD=OFF \
    -DPHYSX_INCLUDE_DIR=/opt/PhysX/physx/include \
    -DPHYSX_LIBRARIES="/opt/PhysX/physx/bin/linux.x86_64/release/libPhysXExtensions_static_64.a;/opt/PhysX/physx/bin/linux.x86_64/release/libPhysX_static_64.a;/opt/PhysX/physx/bin/linux.x86_64/release/libPhysXCommon_static_64.a;/opt/PhysX/physx/bin/linux.x86_64/release/libPhysXFoundation_static_64.a" \
    && cmake --build build --parallel

FROM ubuntu:24.04 AS runtime

ARG DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
    libgl1 \
    libglu1-mesa \
    libglfw3 \
    libx11-6 \
    libxcursor1 \
    libxi6 \
    libxinerama1 \
    libxrandr2 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
COPY --from=builder /workspace/build/physx_billiards /app/physx_billiards

CMD ["/app/physx_billiards"]

# The build needs cmake, a C++17 compiler and the network once, for googletest.
FROM ros:jazzy-ros-base AS build

RUN apt-get update \
 && apt-get install -y --no-install-recommends cmake g++ make ca-certificates \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt ./
COPY include ./include
COPY src ./src
COPY cmd ./cmd
COPY test ./test

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
 && cmake --build build -j"$(nproc)" \
 && cd build && ctest --output-on-failure

FROM ros:jazzy-ros-base
COPY --from=build /src/build/canopen-sdo /usr/local/bin/canopen-sdo
ENTRYPOINT ["/usr/local/bin/canopen-sdo"]

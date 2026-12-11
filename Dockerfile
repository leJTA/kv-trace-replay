# BUILD
FROM debian:trixie-slim AS builder

# install dependencies
RUN apt update && apt install -y git gcc build-essential cmake libboost-program-options-dev \
    libmemcached-dev librocksdb-dev

# copy source
RUN mkdir -p /usr/local/src/kv-trace-replay
COPY src /usr/local/src/kv-trace-replay/src
COPY CMakeLists.txt /usr/local/src/kv-trace-replay/.

# build source
WORKDIR /usr/local/src/kv-trace-replay
RUN cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
RUN cmake --build build/release -j

# PRODUCTION
FROM debian:trixie-slim

ARG UID=10000
ARG GID=10001

RUN groupadd -g ${GID} appuser && \
    useradd -m -r -u ${UID} -g ${GID} appuser


# copy executable
COPY --from=builder /usr/local/src/kv-trace-replay/build/release/bin/* /usr/local/bin/.

# copy libraries
COPY --from=builder /usr/lib/x86_64-linux-gnu/libboost_program_options.so* /usr/lib/x86_64-linux-gnu/.
COPY --from=builder /usr/lib/x86_64-linux-gnu/libmemcached.so* /usr/lib/x86_64-linux-gnu/.
COPY --from=builder /usr/lib/x86_64-linux-gnu/librocksdb.so* /usr/lib/x86_64-linux-gnu/.

# switch to non root user
USER appuser

# startup command
ENTRYPOINT ["kv_trace_replay"]
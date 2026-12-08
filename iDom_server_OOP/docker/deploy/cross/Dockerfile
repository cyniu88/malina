FROM arm64v8/debian:bookworm

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential \
        cmake \
        file \
        git \
        libcurl4-openssl-dev \
        libi2c-dev \
        libmpd-dev \
        libmpdclient-dev \
        libmosquitto-dev \
        libssl-dev \
        pkg-config \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /workspace/iDom_server_OOP

CMD ["bash"]

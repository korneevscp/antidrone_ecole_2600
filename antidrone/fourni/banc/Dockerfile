FROM python:3.13-slim
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev make valgrind gdb strace ltrace xxd && rm -rf /var/lib/apt/lists/*
WORKDIR /w

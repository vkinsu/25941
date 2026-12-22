#!/bin/sh
set -e

cd "$(dirname "$0")"
gcc client.c -o client -lsocket -lnsl
gcc server.c -o server -lsocket -lnsl
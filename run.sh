#!/bin/bash

# Compilare programe
echo "[*] Compiling server..."
g++ server.cpp -o server -lsqlite3

echo "[*] Compiling client..."
g++ client.cpp -o client

echo "[*] Starting server in new terminal..."
gnome-terminal -- bash -c "./server; exec bash"

sleep 1   # dăm timp serverului să pornească

echo "[*] Starting client in new terminal..."
gnome-terminal -- bash -c "./client; exec bash"

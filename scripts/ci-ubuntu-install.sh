#!/usr/bin/env bash
set -euo pipefail

# Hosted runners also configure unrelated third-party feeds. Only consult
# Ubuntu for these build dependencies, without modifying the runner's sources.
sources=/etc/apt/sources.list.d/ubuntu.sources
if [[ ! -s "$sources" ]]; then
    sources=/etc/apt/sources.list
fi
options=(-o "Dir::Etc::sourcelist=$sources" -o Dir::Etc::sourceparts=-
         -o Acquire::Retries=3 -o APT::Update::Error-Mode=any)
sudo apt-get "${options[@]}" update
sudo apt-get "${options[@]}" install -y "$@"

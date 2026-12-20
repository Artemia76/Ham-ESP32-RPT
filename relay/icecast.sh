#!/bin/sh
# Copyright (c) 2026 Gianni Peschiutta (F4IKZ)
# SPDX-License-Identifier: GPL-3.0-or-later
# Build the Icecast configuration from the environment, then start it
set -eu
umask 077
listeners=${MAX_LISTENERS:-20}
# The administration is not used: random password
admin=$(od -An -N24 -tx1 /dev/urandom | tr -d ' \n')
# Other clients: the source, the web page and connections being closed
sed -e "s|@SOURCE_PASSWORD@|$SOURCE_PASSWORD|" -e "s|@ADMIN_PASSWORD@|$admin|" \
    -e "s|@MAX_LISTENERS@|$listeners|" -e "s|@MAX_CLIENTS@|$((listeners + 20))|" \
    /opt/relay/icecast.xml.in > /tmp/icecast.xml
exec icecast2 -c /tmp/icecast.xml

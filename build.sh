#!/bin/bash
# Compile Kazette dans le conteneur « kazette-build » (rien n'est ajouté au système).
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
BOX=kazette-build
if ! podman container exists "$BOX"; then
  toolbox create -y --image registry.fedoraproject.org/fedora-toolbox:45 "$BOX"
  toolbox run -c "$BOX" sudo dnf install -y --setopt=install_weak_deps=False \
    cmake ninja-build gcc-c++ ccache git golang qt6-qtbase-devel qt6-qtbase-private-devel \
    qt6-qtdeclarative-devel qt6-qtwebengine-devel qt6-qttools-devel qt6-qtsvg-devel \
    qt6-qt5compat-devel qt6-qtmultimedia-devel qt6-qtwebchannel-devel qt6-qtpositioning-devel \
    kf6-kirigami-devel kf6-qqc2-desktop-style sqlite-devel
fi
PREFIX="${PREFIX:-$HOME/.local/opt/kazette}"
: "${BUILD:=build}"
# Bibliothèque XMPP, compilée une fois et liée en statique au module XMPP.
QXMPP="$PWD/$BUILD/qxmpp"
if [ ! -e "$QXMPP/ok" ]; then
  toolbox run -c "$BOX" cmake -S src/librssguard-xmpp/src/3rd-party/qxmpp -B "$BUILD/qxmpp-build" -G Ninja -Wno-dev \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$QXMPP" -DCMAKE_INSTALL_LIBDIR=lib \
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON -DBUILD_SHARED=OFF -DBUILD_SHARED_LIBS=OFF -DBUILD_TESTING=OFF -DBUILD_TESTS=OFF \
    -DBUILD_EXAMPLES=OFF -DBUILD_OMEMO=OFF -DWITH_GSTREAMER=OFF \
    -DCMAKE_CXX_COMPILER_LAUNCHER=ccache >/dev/null
  toolbox run -c "$BOX" cmake --build "$BUILD/qxmpp-build" -j "${JOBS:-7}"
  toolbox run -c "$BOX" cmake --install "$BUILD/qxmpp-build" >/dev/null
  touch "$QXMPP/ok"
fi
toolbox run -c "$BOX" cmake -S . -B "$BUILD" -G Ninja -Wno-dev \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" -DCMAKE_INSTALL_LIBDIR=lib64 \
  -DCMAKE_INSTALL_RPATH='$ORIGIN/../lib64;$ORIGIN/..' \
  -DCMAKE_CXX_COMPILER_LAUNCHER=ccache -DCMAKE_C_COMPILER_LAUNCHER=ccache \
  -DIS_DEVBUILD=OFF -DNO_UPDATE_CHECK=ON -DENABLE_MEDIAPLAYER_LIBMPV=OFF -DBUILD_XMPP_PLUGIN=ON -Dqxmpp_ROOT="$QXMPP" \
  -DKAZETTE_TESTS="${TESTS:-OFF}" >/dev/null
toolbox run -c "$BOX" cmake --build "$BUILD" -j "${JOBS:-7}"

# Modified for Deskflow Edges by Albert7519 on 2026-12-27.
# SPDX-FileCopyrightText: (C) 2024 - 2025 Chris Rizzitello <sithlord48@gmail.com>
# SPDX-FileCopyrightText: (C) 2012 - 2024 Symless Ltd
# SPDX-FileCopyrightText: (C) 2009 - 2012 Nick Bolton
# SPDX-License-Identifier: MIT

# Apple has to use static libraries because "Use of the Apple-provided OpenSSL
# libraries by apps is strongly discouraged."
# https://developer.apple.com/library/archive/documentation/Security/Conceptual/cryptoservices/SecureNetworkCommunicationAPIs/SecureNetworkCommunicationAPIs.html
if(APPLE)
  set(OPENSSL_USE_STATIC_LIBS TRUE)
endif()

find_package(Qt6 ${REQUIRED_QT_VERSION} REQUIRED COMPONENTS Network)
find_package(OpenSSL ${REQUIRED_OPENSSL_VERSION} REQUIRED COMPONENTS SSL Crypto)

add_library(net STATIC
  Fingerprint.cpp
  Fingerprint.h
  FingerprintDatabase.cpp
  FingerprintDatabase.h
  IDataSocket.cpp
  IDataSocket.h
  IListenSocket.h
  ISocket.h
  ISocketFactory.h
  ISocketMultiplexerJob.h
  NetworkAddress.cpp
  NetworkAddress.h
  SecureListenSocket.cpp
  SecureListenSocket.h
  SecurityLevel.h
  SecureSocket.cpp
  SecureSocket.h
  SocketException.cpp
  SocketException.h
  SocketMultiplexer.cpp
  SocketMultiplexer.h
  SecureUtils.cpp
  SecureUtils.h
  SslLogger.cpp
  SslLogger.h
  TCPListenSocket.cpp
  TCPListenSocket.h
  TCPSocket.cpp
  TCPSocket.h
  TCPSocketFactory.cpp
  TCPSocketFactory.h
  TSocketMultiplexerMethodJob.h
)

# Keep compiler-provided source locations in TLS diagnostics relative to
# the checkout. Developers can still use absolute paths in Debug builds.
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  target_compile_options(net PRIVATE "$<$<CONFIG:Release>:-ffile-prefix-map=${PROJECT_SOURCE_DIR}=.>")
endif()

target_link_libraries(
  net
  PUBLIC OpenSSL::SSL OpenSSL::Crypto Qt6::Network common
  PRIVATE mt io)

if(WIN32)
  target_link_libraries(
    net
    PUBLIC OpenSSL::applink
    PRIVATE Crypt32 ws2_32
  )
endif()

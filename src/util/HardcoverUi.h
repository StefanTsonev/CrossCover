#pragma once
#include <HardcoverClient.h>
#include <I18n.h>

inline const char* hardcoverErrorLabel(HardcoverClient::Error error) {
  static constexpr StrId labels[] = {StrId::STR_NONE_OPT,
                                     StrId::STR_HARDCOVER_NO_ACCOUNT,
                                     StrId::STR_MEMORY_ERROR,
                                     StrId::STR_HARDCOVER_ERROR_NETWORK,
                                     StrId::STR_HARDCOVER_ERROR_AUTH,
                                     StrId::STR_HARDCOVER_ERROR_RATE,
                                     StrId::STR_HARDCOVER_ERROR_SERVER,
                                     StrId::STR_HARDCOVER_ERROR_SERVER,
                                     StrId::STR_HARDCOVER_ERROR_API,
                                     StrId::STR_HARDCOVER_ERROR_CLOCK,
                                     StrId::STR_HARDCOVER_ERROR_TLS,
                                     StrId::STR_HARDCOVER_ERROR_SIZE,
                                     StrId::STR_HARDCOVER_ERROR_STORAGE};
  const auto index = static_cast<unsigned>(error);
  return I18N.get(index < sizeof(labels) / sizeof(labels[0]) ? labels[index] : StrId::STR_HARDCOVER_ERROR_SERVER);
}

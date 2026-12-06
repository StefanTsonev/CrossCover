add_executable(HardcoverClientTest HardcoverClientTest.cpp
  ${REPO_ROOT}/lib/Hardcover/HardcoverClient.cpp ${REPO_ROOT}/lib/Hardcover/HardcoverCredentialStore.cpp
  ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp ${REPO_ROOT}/lib/TlsTrust/TlsTrust.cpp)
target_include_directories(HardcoverClientTest PRIVATE stubs
  ${REPO_ROOT}/test/hardcover_credentials/stubs ${REPO_ROOT}/test/persistable_store_atomic/stubs
  ${REPO_ROOT}/lib/Serialization ${REPO_ROOT}/lib/Memory ${REPO_ROOT}/lib/Hardcover ${REPO_ROOT}/lib/TlsTrust)
target_link_libraries(HardcoverClientTest PRIVATE crosspoint_test_common ArduinoJson)
add_test(NAME HardcoverClientTest COMMAND HardcoverClientTest)

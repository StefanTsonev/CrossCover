add_executable(HardcoverCredentialStoreTest HardcoverCredentialStoreTest.cpp
  ${REPO_ROOT}/lib/Hardcover/HardcoverCredentialStore.cpp ${REPO_ROOT}/lib/Serialization/PersistableStore.cpp ${REPO_ROOT}/lib/Serialization/AtomicFile.cpp)
target_include_directories(HardcoverCredentialStoreTest PRIVATE stubs
  ${REPO_ROOT}/test/persistable_store_atomic/stubs ${REPO_ROOT}/lib/Serialization
  ${REPO_ROOT}/lib/Memory ${REPO_ROOT}/lib/Hardcover)
target_link_libraries(HardcoverCredentialStoreTest PRIVATE crosspoint_test_common ArduinoJson)
add_test(NAME HardcoverCredentialStoreTest COMMAND HardcoverCredentialStoreTest)

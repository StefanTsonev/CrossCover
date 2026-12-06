#pragma once
struct TestHardcoverAccount {
  int id = 1;
  int getUserId() const { return id; }
};
inline TestHardcoverAccount TestAccount;
#define HARDCOVER_STORE TestAccount

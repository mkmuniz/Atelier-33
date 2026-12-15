#include <doctest/doctest.h>

#include <string>

#include "Data/HttpTransport.hpp"
#include "Data/Sha256.hpp"

using namespace e33;

TEST_CASE("sha256 bate com os vetores conhecidos")
{
    CHECK(sha256_hex("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256_hex("abc")
          == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(sha256_hex(std::string(1000, 'a'))
          == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");
}

TEST_CASE("so https, ou http de loopback")
{
    CHECK(is_allowed_api_url("https://api.example.com/v1"));
    CHECK(is_allowed_api_url("http://127.0.0.1:8787/v1"));
    CHECK(is_allowed_api_url("http://localhost/v1"));
    CHECK_FALSE(is_allowed_api_url("http://api.example.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://127.0.0.1.evil.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://localhost.evil.com"));
    CHECK_FALSE(is_allowed_api_url("http://localhost@evil.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://localhost:80@evil.com/v1"));
    CHECK_FALSE(is_allowed_api_url("http://localhost:/v1"));
    CHECK_FALSE(is_allowed_api_url("https://x/'; rm -rf ~; '"));
    CHECK_FALSE(is_allowed_api_url(""));
}

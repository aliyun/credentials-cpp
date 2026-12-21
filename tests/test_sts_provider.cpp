#include <alibabacloud/credentials/Exception.hpp>
#include <alibabacloud/credentials/provider/OIDCRoleArnProvider.hpp>
#include <alibabacloud/credentials/provider/RamRoleArnProvider.hpp>
#include <alibabacloud/credentials/provider/StsProvider.hpp>
#include <darabonba/Core.hpp>
#include <darabonba/encode/Encoder.hpp>
#include <darabonba/signature/Signer.hpp>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>
#include <iomanip>
#include <sstream>

namespace {
using namespace AlibabaCloud::Credentials;
using Response = Darabonba::Http::MCurlResponse;
using Request = Darabonba::Http::Request;
using Json = Darabonba::Json;

// 本文件由独立测试目标编译，只替换传输边界，不改变生产库的符号。
std::function<std::shared_ptr<Response>(Request &, const Json &)> responder;

class ReplayBody : public Darabonba::Http::MCurlResponseBody {
public:
  explicit ReplayBody(const std::string &data) : data_(data) {}

  size_t read(char *buffer, size_t size) override {
    const size_t count = (std::min)(size, data_.size() - offset_);
    std::memcpy(buffer, data_.data() + offset_, count);
    offset_ += count;
    return count;
  }

  bool isFinished() const override { return offset_ == data_.size(); }

private:
  std::string data_;
  size_t offset_ = 0;
};

std::shared_ptr<Response> response(int status, const std::string &body) {
  auto result = std::make_shared<Response>();
  result->setStatusCode(status);
  result->setBody(std::make_shared<ReplayBody>(body));
  return result;
}

std::string sha256(const std::string &value) {
  return Darabonba::Encode::Encoder::hexEncode(
      Darabonba::Encode::SHA256::hash(value.data(), value.size()));
}

std::string authorizationFor(const Request &request,
                             const Darabonba::Http::Query &query) {
  const std::string names[] = {"host", "x-acs-action", "x-acs-content-sha256",
                               "x-acs-date", "x-acs-security-token", "x-acs-signature-nonce",
                               "x-acs-version"};
  std::string canonicalHeaders;
  std::string signedHeaders;
  for (const auto &name : names) {
    if (!request.getHeaders().count(name)) continue;
    canonicalHeaders += name + ":" + request.getHeaders().at(name) + "\n";
    if (!signedHeaders.empty()) {
      signedHeaders += ";";
    }
    signedHeaders += name;
  }
  const std::string canonicalRequest =
      request.getMethod() + "\n/\n" + std::string(query) + "\n" +
      canonicalHeaders + "\n" + signedHeaders + "\n" + sha256("");
  const auto signature = Darabonba::Signature::Signer::HmacSHA256Sign(
      "ACS3-HMAC-SHA256\n" + sha256(canonicalRequest), "test-secret");
  return "ACS3-HMAC-SHA256 Credential=test-ak,SignedHeaders=" + signedHeaders +
         ",Signature=" + Darabonba::Encode::Encoder::hexEncode(signature);
}

class StsProviderTest : public ::testing::Test {
protected:
  void SetUp() override {
    std::ostringstream suffix;
    suffix << std::time(nullptr) << "-" << this;
    tokenPath_ = "test-sts-oidc-token-" + suffix.str() + ".txt";
    std::ofstream tokenFile(tokenPath_);
    ASSERT_TRUE(tokenFile.good());
    tokenFile << "test.oidc.token";
    tokenFile.close();

    const auto expires = std::time(nullptr) + 7200;
    std::ostringstream expiration;
    expiration << std::put_time(std::gmtime(&expires), "%Y-%m-%dT%H:%M:%SZ");
    success_ = Json{{"RequestId", "test-request"},
                    {"AssumedRoleUser", Json::object()},
                    {"Credentials", {{"AccessKeyId", "test-sts-ak"},
                                     {"AccessKeySecret", "test-sts-secret"},
                                     {"SecurityToken", "test-sts-token"},
                                     {"Expiration", expiration.str()}}}};
    responder = [this](Request &request, const Json &runtime) {
      EXPECT_EQ("POST", request.getMethod());
      EXPECT_EQ("https", request.getProtocol());
      EXPECT_EQ("2015-04-01", request.getHeaders().at("x-acs-version"));
      EXPECT_EQ("3600", request.getQuery().at("DurationSeconds"));
      EXPECT_EQ(2500, runtime.at("readTimeout").get<int>());
      EXPECT_EQ(1500, runtime.at("connectTimeout").get<int>());
      const auto format = request.getQuery().find("Format");
      const bool isJson =
          format != request.getQuery().end() && format->second == "JSON";
      EXPECT_TRUE(isJson);
      // 重现服务端默认 XML 的格式契约，避免固定 JSON 的 mock 掩盖回归。
      return response(200, isJson ? success_.dump() : "<AssumeRoleResponse/>");
    };
  }

  void TearDown() override {
    responder = nullptr;
    std::remove(tokenPath_.c_str());
  }

  std::unique_ptr<Provider>
  provider(bool oidc, const std::string &endpoint = "sts.aliyuncs.com",
           const std::string &policy = "", const std::string &externalId = "",
           const std::string &token = "") {
    auto config = std::make_shared<Models::Config>();
    config->setAccessKeyId("test-ak")
        .setAccessKeySecret("test-secret")
        .setRoleArn("acs:ram::123456789012:role/test-role")
        .setRoleSessionName("test-session")
        .setDurationSeconds(3600)
        .setRoleSessionExpiration(3600)
        .setStsEndpoint(endpoint)
        .setConnectTimeout(1500)
        .setTimeout(2500);
    config->setExternalId(externalId).setSecurityToken(token);
    if (!policy.empty()) {
      config->setPolicy(policy);
    }
    if (oidc) {
      config->setOidcProviderArn("acs:ram::123456789012:oidc-provider/test-provider")
          .setOidcTokenFilePath(tokenPath_);
      return std::unique_ptr<Provider>(new OIDCRoleArnProvider(config));
    }
    return std::unique_ptr<Provider>(new RamRoleArnProvider(config));
  }

  void expectCredential(const Models::CredentialModel &credential, bool oidc) {
    EXPECT_EQ("test-sts-ak", credential.getAccessKeyId());
    EXPECT_EQ("test-sts-secret", credential.getAccessKeySecret());
    EXPECT_EQ("test-sts-token", credential.getSecurityToken());
    EXPECT_EQ(oidc ? Constant::OIDC_ROLE_ARN : Constant::RAM_ROLE_ARN,
              credential.getType());
    EXPECT_EQ(oidc ? Constant::OIDC_ROLE_ARN : Constant::RAM_ROLE_ARN,
              credential.getProviderName());
  }

  std::string tokenPath_;
  Json success_;
};

TEST_F(StsProviderTest, OidcRequestsJsonAtPublicAndVpcEndpoints) {
  const auto fallback = responder;
  for (const std::string endpoint :
       {"sts.aliyuncs.com", "sts-vpc.cn-hangzhou.aliyuncs.com"}) {
    responder = [&, endpoint](Request &request, const Json &runtime) {
      EXPECT_EQ(endpoint, request.getHeaders().at("host"));
      EXPECT_EQ("AssumeRoleWithOIDC", request.getHeaders().at("x-acs-action"));
      EXPECT_EQ("test.oidc.token", request.getQuery().at("OIDCToken"));
      EXPECT_EQ(0u, request.getHeaders().count("Authorization"));
      return fallback(request, runtime);
    };
    expectCredential(provider(true, endpoint)->getCredential(), true);
  }
}

TEST_F(StsProviderTest, RamParsesSuccessfulJsonWithoutCodeAndSignsFormat) {
  ASSERT_EQ(0u, success_.count("Code"));
  const auto fallback = responder;
  for (const std::string endpoint :
       {"sts.aliyuncs.com", "sts-vpc.cn-hangzhou.aliyuncs.com"}) {
    responder = [&, endpoint](Request &request, const Json &runtime) {
      EXPECT_EQ(endpoint, request.getHeaders().at("host"));
      EXPECT_EQ("AssumeRole", request.getHeaders().at("x-acs-action"));
      EXPECT_EQ(authorizationFor(request, request.getQuery()),
                request.getHeaders().at("Authorization"));
      auto withoutFormat = request.getQuery();
      withoutFormat.erase("Format");
      EXPECT_NE(authorizationFor(request, withoutFormat),
                request.getHeaders().at("Authorization"));
      return fallback(request, runtime);
    };
    expectCredential(provider(false, endpoint)->getCredential(), false);
  }
}

TEST_F(StsProviderTest, ExternalIdIsSignedOnlyForAssumeRole) {
  const auto fallback = responder;
  for (bool temporary : {false, true}) {
    responder = [&, temporary](Request &request, const Json &runtime) {
      EXPECT_EQ("tenant+1/example", request.getQuery().at("ExternalId"));
      EXPECT_EQ(temporary ? 1u : 0u, request.getHeaders().count("x-acs-security-token"));
      EXPECT_EQ(authorizationFor(request, request.getQuery()),
                request.getHeaders().at("Authorization"));
      return fallback(request, runtime);
    };
    expectCredential(provider(false, "sts.aliyuncs.com", "", "tenant+1/example",
                              temporary ? "session-token" : "")->getCredential(), false);
  }
  responder = [&](Request &request, const Json &runtime) {
    EXPECT_EQ(0u, request.getQuery().count("ExternalId"));
    return fallback(request, runtime);
  };
  expectCredential(provider(true, "sts.aliyuncs.com", "", "ignored")->getCredential(), true);
  expectCredential(provider(false)->getCredential(), false);
}

TEST_F(StsProviderTest, ComposedProviderSignsExternalIdAndSession) {
  const auto fallback = responder;
  responder = [&](Request &request, const Json &runtime) {
    EXPECT_EQ("for-test", request.getQuery().at("ExternalId"));
    EXPECT_EQ("session-token", request.getHeaders().at("x-acs-security-token"));
    EXPECT_EQ(authorizationFor(request, request.getQuery()),
              request.getHeaders().at("Authorization"));
    return fallback(request, runtime);
  };
  Models::Config config;
  config.setRoleArn("acs:ram::123456789012:role/test-role")
      .setConnectTimeout(1500).setTimeout(2500).setExternalId("for-test");
  auto source = std::make_shared<StsProvider>("test-ak", "test-secret", "session-token");
  RamRoleArnProvider role(config, source);
  expectCredential(role.getCredential(), false);
  EXPECT_THROW(RamRoleArnProvider(config, nullptr), CredentialException);
  config.setAccessKeyId("conflicting-source");
  EXPECT_THROW(RamRoleArnProvider(config, source), CredentialException);
}

TEST_F(StsProviderTest, PoliciesRemainInQueryAndRamSignature) {
  const std::string policy =
      R"({"Version":"1","Statement":[{"Resource":"acs:oss:*:*:bucket/a+b"}]})";
  const auto fallback = responder;
  for (const bool oidc : {true, false}) {
    responder = [&, oidc](Request &request, const Json &runtime) {
      EXPECT_EQ(policy, request.getQuery().at("Policy"));
      if (!oidc) {
        EXPECT_EQ(authorizationFor(request, request.getQuery()),
                  request.getHeaders().at("Authorization"));
      }
      return fallback(request, runtime);
    };
    expectCredential(provider(oidc, "sts.aliyuncs.com", policy)->getCredential(),
                     oidc);
  }
}

TEST_F(StsProviderTest, RamStillAcceptsExplicitSuccessCode) {
  success_["Code"] = "Success";
  expectCredential(provider(false)->getCredential(), false);
}

TEST_F(StsProviderTest, RamStillRejectsExplicitErrorCode) {
  success_["Code"] = "AccessDenied";
  EXPECT_THROW(provider(false)->getCredential(), CredentialException);
}

TEST_F(StsProviderTest, HttpErrorsPreserveResponseBody) {
  for (const std::string body : {"<Error><Code>AccessDenied</Code></Error>",
                                 "{\"Code\":\"AccessDenied\"}"}) {
    responder = [body](Request &, const Json &) { return response(403, body); };
    for (const bool oidc : {true, false}) {
      try {
        provider(oidc)->getCredential();
        FAIL() << "HTTP 403 必须拒绝刷新";
      } catch (const CredentialException &error) {
        EXPECT_EQ(body, error.what());
      }
    }
  }
}

TEST_F(StsProviderTest, MissingCredentialsAreNotTreatedAsSuccess) {
  responder = [](Request &, const Json &) { return response(200, "{}"); };
  for (const bool oidc : {true, false}) {
    EXPECT_THROW(provider(oidc)->getCredential(), std::exception);
  }
}

TEST_F(StsProviderTest, ValidCredentialsAreCached) {
  const auto fallback = responder;
  int calls = 0;
  responder = [&](Request &request, const Json &runtime) {
    ++calls;
    return fallback(request, runtime);
  };
  for (const bool oidc : {true, false}) {
    auto credentials = provider(oidc);
    expectCredential(credentials->getCredential(), oidc);
    expectCredential(credentials->getCredential(), oidc);
  }
  EXPECT_EQ(2, calls);
}
} // namespace

namespace Darabonba {
// 独立目标直接编译真实 provider；mock 不进入生产库或其它测试。
std::future<std::shared_ptr<Http::MCurlResponse>>
Core::doAction(Http::Request &request, const Json &runtime) {
  std::promise<std::shared_ptr<Http::MCurlResponse>> promise;
  try {
    promise.set_value(responder(request, runtime));
  } catch (...) {
    promise.set_exception(std::current_exception());
  }
  return promise.get_future();
}

std::string Core::uuid() { return "test-signature-nonce"; }
} // namespace Darabonba

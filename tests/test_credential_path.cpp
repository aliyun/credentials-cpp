#include <gtest/gtest.h>

#include <atomic>
#include <cstdlib>
#include <ctime>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <alibabacloud/credentials/CredentialPath.hpp>
#include <alibabacloud/credentials/AuthUtil.hpp>
#include <alibabacloud/credentials/Exception.hpp>
#include <alibabacloud/credentials/Model.hpp>
#include <alibabacloud/credentials/provider/AccessKeyProvider.hpp>
#include <alibabacloud/credentials/provider/CLIProfileProvider.hpp>
#include <alibabacloud/credentials/provider/DefaultProvider.hpp>
#include <alibabacloud/credentials/provider/EcsRamRoleProvider.hpp>
#include <alibabacloud/credentials/provider/OIDCRoleArnProvider.hpp>
#include <alibabacloud/credentials/provider/CloudSSOCredentialsProvider.hpp>
#include <alibabacloud/credentials/provider/OAuthCredentialsProvider.hpp>
#include <alibabacloud/credentials/provider/RsaKeyPairProvider.hpp>
#include <alibabacloud/credentials/provider/ProfileProvider.hpp>
#include <alibabacloud/credentials/provider/RamRoleArnProvider.hpp>
#include <alibabacloud/credentials/provider/RefreshableProvider.hpp>
#include <alibabacloud/credentials/provider/StsProvider.hpp>
#include <alibabacloud/credentials/provider/URLProvider.hpp>

#ifndef _WIN32
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#if defined(_WIN32) || defined(_WIN64)
static inline int setenv(const char *name, const char *value, int /*overwrite*/) {
  return _putenv_s(name, value);
}
static inline int unsetenv(const char *name) { return _putenv_s(name, ""); }
#endif

using namespace AlibabaCloud::Credentials;

namespace {

// Saves and restores a set of environment variables so tests can freely
// influence provider constructors without leaking state between cases.
class EnvGuard {
public:
  EnvGuard() = default;
  EnvGuard(const EnvGuard &) = delete;
  EnvGuard &operator=(const EnvGuard &) = delete;
  ~EnvGuard() {
    for (const auto &entry : tracked_) {
      if (entry.second.first) {
        setenv(entry.first.c_str(), entry.second.second.c_str(), 1);
      } else {
        unsetenv(entry.first.c_str());
      }
    }
  }

  void track(const std::string &name) {
    if (tracked_.find(name) != tracked_.end()) {
      return;
    }
    const char *value = std::getenv(name.c_str());
    tracked_[name] = value != nullptr
                         ? std::make_pair(true, std::string(value))
                         : std::make_pair(false, std::string());
  }
  void clear(const std::string &name) {
    track(name);
    unsetenv(name.c_str());
  }
  void set(const std::string &name, const std::string &value) {
    track(name);
    setenv(name.c_str(), value.c_str(), 1);
  }

private:
  std::map<std::string, std::pair<bool, std::string>> tracked_;
};

void clearCredentialEnv(EnvGuard &guard) {
  const char *names[] = {
      "ALIBABA_CLOUD_ACCESS_KEY_ID",
      "ALIBABA_CLOUD_ACCESS_KEY_SECRET",
      "ALIBABA_CLOUD_SECURITY_TOKEN",
      "ALIBABA_CLOUD_OIDC_TOKEN",
      "ALIBABA_CLOUD_OIDC_TOKEN_FILE",
      "ALIBABA_CLOUD_ROLE_ARN",
      "ALIBABA_CLOUD_OIDC_PROVIDER_ARN",
      "ALIBABA_CLOUD_ROLE_SESSION_NAME",
      "ALIBABA_CLOUD_ECS_METADATA",
      "ALIBABA_CLOUD_ECS_METADATA_DISABLED",
      "ALIBABA_CLOUD_CREDENTIALS_URI",
      "ALIBABA_CLOUD_CLI_PROFILE_PATH",
      "ALIBABA_CLOUD_PROFILE",
  };
  for (const char *name : names) {
    guard.clear(name);
  }
}

std::shared_ptr<Models::Config> emptyConfig() {
  return std::make_shared<Models::Config>();
}

std::string temporaryFile(const std::string &suffix) {
#if defined(_WIN32) || defined(_WIN64)
  const char *base = std::getenv("TEMP");
  if (base == nullptr) {
    base = std::getenv("TMP");
  }
  std::string dir = base != nullptr ? base : ".";
  return dir + "\\credentials-path-" + suffix + ".tmp";
#else
  return "/tmp/credentials-path-" + suffix + ".tmp";
#endif
}

std::string ramCredentialsBody() {
  return R"({"Code":"Success","Credentials":{"AccessKeyId":"ak","AccessKeySecret":"sk","SecurityToken":"st","Expiration":"2099-01-01T00:00:00Z"}})";
}

std::string urlCredentialsBody() {
  return R"({"Code":"Success","AccessKeyId":"ak","AccessKeySecret":"sk","SecurityToken":"st","Expiration":"2099-01-01T00:00:00Z"})";
}

std::string oidcCredentialsBody() {
  return R"({"Credentials":{"AccessKeyId":"ak","AccessKeySecret":"sk","SecurityToken":"st","Expiration":"2099-01-01T00:00:00Z"}})";
}

} // namespace

// ==================== Static material (p / e / m) ====================

TEST(CredentialPathStaticTest, ParametersAccessKeyReportsParamsAk) {
  EnvGuard guard;
  clearCredentialEnv(guard);

  AccessKeyProvider direct("akid", "aksecret");
  EXPECT_EQ(direct.getCredential().getCredentialPath(), "p,a");

  auto config = emptyConfig();
  config->setAccessKeyId("akid");
  config->setAccessKeySecret("aksecret");
  AccessKeyProvider fromConfig(config);
  EXPECT_EQ(fromConfig.getCredential().getCredentialPath(), "p,a");
}

TEST(CredentialPathStaticTest, ParametersStsReportsParamsSts) {
  EnvGuard guard;
  clearCredentialEnv(guard);

  StsProvider direct("akid", "aksecret", "token");
  EXPECT_EQ(direct.getCredential().getCredentialPath(), "p,t");

  auto config = emptyConfig();
  config->setAccessKeyId("akid");
  config->setAccessKeySecret("aksecret");
  config->setSecurityToken("token");
  StsProvider fromConfig(config);
  EXPECT_EQ(fromConfig.getCredential().getCredentialPath(), "p,t");
}

TEST(CredentialPathStaticTest, EnvironmentAccessKeyReportsEnvAk) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_ID", "envid");
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_SECRET", "envsecret");

  AccessKeyProvider provider(emptyConfig());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "e,a");
}

TEST(CredentialPathStaticTest, EnvironmentStsReportsEnvSts) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_ID", "envid");
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_SECRET", "envsecret");
  guard.set("ALIBABA_CLOUD_SECURITY_TOKEN", "envtoken");

  StsProvider provider(emptyConfig());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "e,t");
}

TEST(CredentialPathStaticTest, ExplicitStsTokenKeepsEnvironmentKeyProvenance) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_ID", "env-id");
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_SECRET", "env-secret");
  guard.set("ALIBABA_CLOUD_SECURITY_TOKEN", "env-token");

  auto config = emptyConfig();
  config->setSecurityToken("explicit-token");
  StsProvider provider(config);
  const auto snapshot = provider.getCredential();
  EXPECT_EQ(snapshot.getAccessKeyId(), "env-id");
  EXPECT_EQ(snapshot.getAccessKeySecret(), "env-secret");
  EXPECT_EQ(snapshot.getSecurityToken(), "explicit-token");
  EXPECT_EQ(snapshot.getCredentialPath(), "m,t");
}

TEST(CredentialPathStaticTest, MixedMaterialReportsMixedAk) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  // Only the secret comes from the environment.
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_SECRET", "envsecret");

  auto config = emptyConfig();
  config->setAccessKeyId("explicit-id");
  AccessKeyProvider provider(config);
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "m,a");
}

TEST(CredentialPathComposeTest, HelpersPreserveOrderAndDuplicates) {
  EXPECT_EQ(CredentialPath::materialSource(2, 0), "p");
  EXPECT_EQ(CredentialPath::materialSource(0, 2), "e");
  EXPECT_EQ(CredentialPath::materialSource(1, 1), "m");

  EXPECT_EQ(CredentialPath::appendAction("e,a", "r", "t"), "e,a,r,t");
  EXPECT_EQ(CredentialPath::appendAction("e,a,r,t", "r", "t"), "e,a,r,t,r,t");
  EXPECT_EQ(CredentialPath::appendAction("", "f", "t"), "u,f,t");

  EXPECT_EQ(CredentialPath::fromProfile("", "c", ""), "c,a");
  EXPECT_EQ(CredentialPath::fromProfile("", "c", "token"), "c,t");
  EXPECT_EQ(CredentialPath::fromProfile("p,a", "c", ""), "c,a");
  EXPECT_EQ(CredentialPath::fromProfile("e,a,r,t", "c", ""), "e,a,r,t");
  EXPECT_EQ(CredentialPath::fromProfile("e,a,r,t,r,t", "c", ""), "e,a,r,t,r,t");
  EXPECT_EQ(CredentialPath::fromProfile("m,t", "c", "token"), "m,t");
  EXPECT_EQ(CredentialPath::fromProfile("i,f,t", "c", "token"), "i,f,t");
  EXPECT_EQ(CredentialPath::fromProfile("p,t,r,t", "c", "token"), "c,t,r,t");
}

// ==================== Default chain pass-through ====================

TEST(CredentialPathDefaultTest, DefaultProviderPassesThroughInnerPath) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_ID", "envid");
  guard.set("ALIBABA_CLOUD_ACCESS_KEY_SECRET", "envsecret");

  DefaultProvider provider;
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "e,a");
}

// ==================== CLI profile rewrite (c) ====================

TEST(CredentialPathCliTest, CliAccessKeyProfileReportsCliAk) {
  EnvGuard guard;
  clearCredentialEnv(guard);

  const std::string path = temporaryFile("cli-ak");
  {
    std::ofstream file(path);
    file << R"({"current":"dev","profiles":[{"name":"dev","mode":"AK","access_key_id":"akid","access_key_secret":"aksecret"}]})";
  }
  guard.set("ALIBABA_CLOUD_CLI_PROFILE_PATH", path);

  CLIProfileProvider provider("dev");
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "c,a");

  std::remove(path.c_str());
}

TEST(CredentialPathComposeTest, RewriteSourceReplacesKnownSource) {
  EXPECT_EQ(CredentialPath::rewriteSource("", "c"), "");
  EXPECT_EQ(CredentialPath::rewriteSource("p,a", "c"), "c,a");
  EXPECT_EQ(CredentialPath::rewriteSource("e,t", "c"), "c,t");
  EXPECT_EQ(CredentialPath::rewriteSource("s,a", "c"), "c,a");
  EXPECT_EQ(CredentialPath::rewriteSource("i,f,t", "c"), "c,f,t");
  EXPECT_EQ(CredentialPath::rewriteSource("o", "c"), "c");
  EXPECT_EQ(CredentialPath::rewriteSource("k,q,y", "c"), "c,q,y");
  EXPECT_EQ(CredentialPath::rewriteSource("h,g,t", "c"), "c,g,t");
  EXPECT_EQ(CredentialPath::rewriteSource("x,g,t", "c"), "c,g,t");
  EXPECT_EQ(CredentialPath::rewriteSource("m,a", "c"), "c,a");
  EXPECT_EQ(CredentialPath::rewriteSource("u", "c"), "c");
  EXPECT_EQ(CredentialPath::rewriteSource("j,a", "c"), "c,a");
  // A path whose first token is not a known source keeps the whole path.
  EXPECT_EQ(CredentialPath::rewriteSource("foo,a", "c"), "c,foo,a");
}

TEST(CredentialPathComposeTest, EndpointHelpersNormalize) {
  EXPECT_EQ(AuthUtil::getEndpointUrl("sts.aliyuncs.com"),
            "https://sts.aliyuncs.com");
  EXPECT_EQ(AuthUtil::getEndpointUrl("http://127.0.0.1:8080/"),
            "http://127.0.0.1:8080");
  EXPECT_EQ(AuthUtil::getEndpointUrl("http://127.0.0.1:8080///"),
            "http://127.0.0.1:8080");
  EXPECT_EQ(AuthUtil::getEndpointHost("http://127.0.0.1:8080/path"),
            "127.0.0.1:8080");
  EXPECT_EQ(AuthUtil::getEndpointHost("sts.aliyuncs.com"), "sts.aliyuncs.com");
}

TEST(CredentialPathProfileTest, SdkProfileReportsSdkSource) {
  EnvGuard guard;
  clearCredentialEnv(guard);

  const std::string path = temporaryFile("sdk-profile");
  {
    std::ofstream file(path);
    file << "[default]\n"
            "enable=true\n"
            "type=access_key\n"
            "access_key_id=akid\n"
            "access_key_secret=aksecret\n";
  }
  guard.set("ALIBABA_CLOUD_CREDENTIALS_FILE", path);
  guard.set("ALIBABA_CLOUD_PROFILE", "default");

  ProfileProvider provider;
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "s,a");

  std::remove(path.c_str());
}

#ifndef _WIN32

namespace {

// Minimal HTTP/1.1 server that replies to a fixed sequence of queued responses.
// It lets the unit tests exercise real provider refresh code paths without
// reaching any cloud endpoint.
class MockHttpServer {
public:
  MockHttpServer() = default;
  MockHttpServer(const MockHttpServer &) = delete;
  MockHttpServer &operator=(const MockHttpServer &) = delete;

  ~MockHttpServer() { stop(); }

  void enqueue(int status, std::string body) {
    responses_.emplace_back(status, std::move(body));
  }

  bool start() {
    listener_ = socket(AF_INET, SOCK_STREAM, 0);
    if (listener_ < 0) {
      return false;
    }
    int reuse = 1;
    setsockopt(listener_, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
    if (::bind(listener_, reinterpret_cast<sockaddr *>(&address),
               sizeof(address)) != 0 ||
        listen(listener_, 8) != 0) {
      return false;
    }
    socklen_t size = sizeof(address);
    if (getsockname(listener_, reinterpret_cast<sockaddr *>(&address), &size) !=
        0) {
      return false;
    }
    port_ = ntohs(address.sin_port);
    worker_ = std::thread([this]() { run(); });
    return true;
  }

  std::string endpoint() const {
    return "http://127.0.0.1:" + std::to_string(port_);
  }

  std::string hostPort() const {
    return "127.0.0.1:" + std::to_string(port_);
  }

  std::size_t requestCount() {
    std::lock_guard<std::mutex> lock(mutex_);
    return requests_.size();
  }

  std::string requestAt(std::size_t index) {
    std::lock_guard<std::mutex> lock(mutex_);
    return requests_.at(index);
  }

  void stop() {
    stop_.store(true);
    if (listener_ >= 0) {
      ::close(listener_);
      listener_ = -1;
    }
    if (worker_.joinable()) {
      worker_.join();
    }
  }

private:
  void run() {
    for (std::size_t i = 0; i < responses_.size() && !stop_.load(); ++i) {
      pollfd ready{listener_, POLLIN, 0};
      if (poll(&ready, 1, 8000) <= 0) {
        break;
      }
      int client = accept(listener_, nullptr, nullptr);
      if (client < 0) {
        break;
      }
      timeval timeout{5, 0};
      setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
      std::string request;
      char buffer[2048];
      while (request.find("\r\n\r\n") == std::string::npos) {
        const auto length = recv(client, buffer, sizeof(buffer), 0);
        if (length <= 0) {
          break;
        }
        request.append(buffer, static_cast<std::size_t>(length));
      }
      {
        std::lock_guard<std::mutex> lock(mutex_);
        requests_.push_back(request);
      }
      const auto &response = responses_[i];
      std::string payload = "HTTP/1.1 " + std::to_string(response.first) +
                            " OK\r\nContent-Type: application/json\r\n"
                            "Connection: close\r\nContent-Length: " +
                            std::to_string(response.second.size()) + "\r\n\r\n" +
                            response.second;
      ::send(client, payload.data(), payload.size(), 0);
      ::close(client);
    }
  }

  int listener_ = -1;
  unsigned port_ = 0;
  std::thread worker_;
  std::atomic<bool> stop_{false};
  std::mutex mutex_;
  std::vector<std::string> requests_;
  std::vector<std::pair<int, std::string>> responses_;
};

std::shared_ptr<PrefetchStrategy> syncPrefetch() {
  return std::make_shared<OneCallerBlocksPrefetch>();
}

void disableProxyForLocalhost(EnvGuard &guard) {
  guard.set("no_proxy", "127.0.0.1,localhost");
  guard.set("NO_PROXY", "127.0.0.1,localhost");
}

} // namespace

TEST(CredentialPathNetworkTest, EcsInstanceRoleReportsInstanceFlow) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, "mock-token");
  server.enqueue(200, R"({"Code":"Success","AccessKeyId":"ak","AccessKeySecret":"sk","SecurityToken":"st","Expiration":"2099-01-01T00:00:00Z"})");
  ASSERT_TRUE(server.start());

  EcsRamRoleProvider provider("test-role", false, false,
                              StaleValueBehavior::STRICT_, syncPrefetch(),
                              server.hostPort());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "i,f,t");
  // One acquisition: token fetch + metadata fetch.
  EXPECT_EQ(server.requestCount(), 2u);
}

TEST(CredentialPathNetworkTest, UriProviderReportsSts) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, urlCredentialsBody());
  ASSERT_TRUE(server.start());

  URLProvider provider(server.endpoint() + "/credentials",
                       StaleValueBehavior::STRICT_, syncPrefetch());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "h,t");
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, RsaFileExchangeAndCacheKeepTheSessionKeyPath) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);
  MockHttpServer server;
  server.enqueue(200, R"({"Code":"Success","SessionAccessKey":{"SessionAccessKeyId":"session-ak","SessionAccessKeySecret":"session-sk","Expiration":"2099-01-01T00:00:00Z"}})");
  ASSERT_TRUE(server.start());
  const auto filename = temporaryFile("rsa-cp");
  {
    std::ofstream file(filename);
    file << "fixture-private-key";
  }
  auto config = emptyConfig();
  config->setPublicKeyId("test-id").setPrivateKeyFile(filename).setStsEndpoint(server.endpoint());
  RsaKeyPairProvider provider(config, StaleValueBehavior::STRICT_, syncPrefetch());
  std::remove(filename.c_str());

  const auto first = provider.getCredential();
  const auto cached = provider.getCredential();
  EXPECT_EQ(first.getAccessKeyId(), "session-ak");
  EXPECT_EQ(first.getAccessKeySecret(), "session-sk");
  EXPECT_EQ(first.getCredentialPath(), "k,q,a");
  EXPECT_EQ(cached.getCredentialPath(), first.getCredentialPath());
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, OAuthBearerExchangeAndCacheShareThePublicSnapshot) {
  EnvGuard guard;
  disableProxyForLocalhost(guard);
  MockHttpServer server;
  server.enqueue(200, R"({"access_token":"test-token","expires_in":3600})");
  ASSERT_TRUE(server.start());
  OAuthCredentialsProvider provider("fixture-client", "fixture-secret", server.endpoint() + "/token");
  const auto first = provider.getCredential();
  const auto cached = provider.getCredential();
  EXPECT_EQ(first.getType(), Constant::BEARER);
  EXPECT_EQ(first.getBearerToken(), "test-token");
  EXPECT_EQ(first.getCredentialPath(), "p,v,b");
  EXPECT_EQ(cached.getBearerToken(), first.getBearerToken());
  EXPECT_EQ(cached.getCredentialPath(), first.getCredentialPath());
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, CloudSsoExchangeAndCacheShareThePublicSnapshot) {
  EnvGuard guard;
  disableProxyForLocalhost(guard);
  MockHttpServer server;
  server.enqueue(200, R"({"Code":"Success","RoleCredentials":{"AccessKeyId":"sso-ak","AccessKeySecret":"sso-sk","SecurityToken":"sso-sts","Expiration":"2099-01-01T00:00:00Z"}})");
  ASSERT_TRUE(server.start());
  auto config = emptyConfig();
  config->setRoleName("test-role").setStsEndpoint(server.endpoint());
  CloudSSOCredentialsProvider provider(config);
  const auto first = provider.getCredential();
  const auto cached = provider.getCredential();
  EXPECT_EQ(first.getAccessKeyId(), "sso-ak");
  EXPECT_EQ(first.getProviderName(), Constant::CLOUD_SSO);
  EXPECT_EQ(first.getSecurityToken(), "sso-sts");
  EXPECT_EQ(first.getCredentialPath(), "p,l,t");
  EXPECT_EQ(cached.getCredentialPath(), first.getCredentialPath());
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, OidcTokenParametersOverrideEnvironmentAndFile) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);
  guard.set("ALIBABA_CLOUD_OIDC_TOKEN", "env-token");

  MockHttpServer server;
  server.enqueue(200, oidcCredentialsBody());
  server.enqueue(200, oidcCredentialsBody());
  ASSERT_TRUE(server.start());

  auto config = emptyConfig();
  config->setRoleArn("acs:ram::100:role/demo");
  config->setOidcProviderArn("acs:ram::100:oidc-provider/demo");
  config->setStsEndpoint(server.endpoint());
  config->setOidcTokenFilePath(temporaryFile("unused-oidc-token"));

  OIDCRoleArnProvider fromEnvironment(config, StaleValueBehavior::STRICT_,
                                     syncPrefetch());
  EXPECT_EQ(fromEnvironment.getCredential().getCredentialPath(), "e,w,t");
  ASSERT_EQ(server.requestCount(), 1u);
  EXPECT_NE(server.requestAt(0).find("OIDCToken=env-token"), std::string::npos);

  config->setOidcToken("config-token");
  OIDCRoleArnProvider fromConfig(config, StaleValueBehavior::STRICT_,
                                syncPrefetch());
  EXPECT_EQ(fromConfig.getCredential().getCredentialPath(), "p,w,t");
  ASSERT_EQ(server.requestCount(), 2u);
  EXPECT_NE(server.requestAt(1).find("OIDCToken=config-token"), std::string::npos);
}

TEST(CredentialPathNetworkTest, OidcEnvTokenFileReportsEnvFileOidc) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  const std::string tokenFile = temporaryFile("oidc-token");
  {
    std::ofstream file(tokenFile);
    file << "file-token";
  }
  guard.set("ALIBABA_CLOUD_OIDC_TOKEN_FILE", tokenFile);

  MockHttpServer server;
  server.enqueue(200, oidcCredentialsBody());
  ASSERT_TRUE(server.start());

  auto config = emptyConfig();
  config->setRoleArn("acs:ram::100:role/demo");
  config->setOidcProviderArn("acs:ram::100:oidc-provider/demo");
  config->setStsEndpoint(server.endpoint());

  OIDCRoleArnProvider provider(config, StaleValueBehavior::STRICT_,
                               syncPrefetch());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "e,o,w,t");

  std::remove(tokenFile.c_str());
}

TEST(CredentialPathNetworkTest, OidcParametersTokenReportsParamsOidc) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, oidcCredentialsBody());
  ASSERT_TRUE(server.start());

  OIDCRoleArnProvider provider(
      "acs:ram::100:role/demo", "acs:ram::100:oidc-provider/demo", "",
      "credentials-cpp-session", nullptr, 3600, "cn-hangzhou",
      server.endpoint(), StaleValueBehavior::STRICT_, syncPrefetch(),
      "param-token");
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "p,w,t");
}

TEST(CredentialPathNetworkTest, RamRoleArnEnvAccessKeyAppendsAssumeRole) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, ramCredentialsBody());
  ASSERT_TRUE(server.start());

  auto inner = std::make_shared<AccessKeyProvider>(
      "akid", "aksecret", CredentialPath::SOURCE_ENV);
  RamRoleArnProvider provider(inner, "acs:ram::100:role/demo", "session",
                              nullptr, 3600, "cn-hangzhou",
                              server.endpoint(), StaleValueBehavior::STRICT_,
                              syncPrefetch());

  const auto credential = provider.getCredential();
  EXPECT_EQ(credential.getCredentialPath(), "e,a,r,t");
  // Loading role configuration from a profile keeps the environment source.
  EXPECT_EQ(CredentialPath::fromProfile(credential.getCredentialPath(),
                                        CredentialPath::SOURCE_CLI,
                                        credential.getSecurityToken()),
            "e,a,r,t");
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, RamRoleArnEnvStsKeepsInnerType) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, ramCredentialsBody());
  ASSERT_TRUE(server.start());

  auto inner = std::make_shared<StsProvider>(
      "akid", "aksecret", "inner-token", CredentialPath::SOURCE_ENV);
  RamRoleArnProvider provider(inner, "acs:ram::100:role/demo", "session",
                              nullptr, 3600, "cn-hangzhou",
                              server.endpoint(), StaleValueBehavior::STRICT_,
                              syncPrefetch());

  EXPECT_EQ(provider.getCredential().getCredentialPath(), "e,t,r,t");
}

TEST(CredentialPathNetworkTest, RamRoleArnConfigUsesBaseSts) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, ramCredentialsBody());
  ASSERT_TRUE(server.start());

  auto config = std::make_shared<AlibabaCloud::Credentials::Models::Config>();
  config->setAccessKeyId("akid").setAccessKeySecret("aksecret")
      .setSecurityToken("inner-token").setRoleArn("acs:ram::100:role/demo")
      .setRoleSessionName("session").setStsEndpoint(server.endpoint());
  RamRoleArnProvider provider(config, StaleValueBehavior::STRICT_, syncPrefetch());

  const auto credential = provider.getCredential();
  EXPECT_EQ(credential.getCredentialPath(), "p,t,r,t");
  EXPECT_EQ(CredentialPath::fromProfile(credential.getCredentialPath(), "c",
                                        credential.getSecurityToken()),
            "c,t,r,t");
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, RamRoleArnNestedKeepsEveryAction) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, ramCredentialsBody());
  server.enqueue(200, ramCredentialsBody());
  ASSERT_TRUE(server.start());

  auto inner = std::make_shared<AccessKeyProvider>(
      "akid", "aksecret", CredentialPath::SOURCE_ENV);
  auto first = std::make_shared<RamRoleArnProvider>(
      inner, "acs:ram::100:role/first", "session", nullptr, 3600,
      "cn-hangzhou", server.endpoint(), StaleValueBehavior::STRICT_,
      syncPrefetch());
  auto second = std::make_shared<RamRoleArnProvider>(
      first, "acs:ram::100:role/second", "session", nullptr, 3600,
      "cn-hangzhou", server.endpoint(), StaleValueBehavior::STRICT_,
      syncPrefetch());

  const auto credential = second->getCredential();
  EXPECT_EQ(credential.getCredentialPath(), "e,a,r,t,r,t");
  EXPECT_EQ(CredentialPath::fromProfile(credential.getCredentialPath(),
                                        CredentialPath::SOURCE_CLI,
                                        credential.getSecurityToken()),
            "e,a,r,t,r,t");
  EXPECT_EQ(server.requestCount(), 2u);
}

TEST(CredentialPathNetworkTest, EcsResolvesEmptyRoleNameFromMetadata) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, "mock-token");
  server.enqueue(200, "resolved-role");
  server.enqueue(200, "mock-token");
  server.enqueue(200, R"({"Code":"Success","AccessKeyId":"ak","AccessKeySecret":"sk","SecurityToken":"st","Expiration":"2099-01-01T00:00:00Z"})");
  ASSERT_TRUE(server.start());

  EcsRamRoleProvider provider("", false, false, StaleValueBehavior::STRICT_,
                              syncPrefetch(), server.hostPort());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "i,f,t");
  // Role-name discovery + credential fetch, each with an IMDSv2 token.
  EXPECT_EQ(server.requestCount(), 4u);
}

TEST(CredentialPathNetworkTest, OidcConfigTokenReportsParamsOidc) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, oidcCredentialsBody());
  ASSERT_TRUE(server.start());

  auto config = emptyConfig();
  config->setRoleArn("acs:ram::100:role/demo");
  config->setOidcProviderArn("acs:ram::100:oidc-provider/demo");
  config->setOidcToken("config-token");
  config->setStsEndpoint(server.endpoint());

  OIDCRoleArnProvider provider(config, StaleValueBehavior::STRICT_,
                               syncPrefetch());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "p,w,t");
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, OidcMissingTokenFileThrowsWithoutNetwork) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  ASSERT_TRUE(server.start());

  auto config = emptyConfig();
  config->setRoleArn("acs:ram::100:role/demo");
  config->setOidcProviderArn("acs:ram::100:oidc-provider/demo");
  config->setOidcTokenFilePath("/nonexistent/credentials-path-oidc.tmp");
  config->setStsEndpoint(server.endpoint());

  OIDCRoleArnProvider provider(config, StaleValueBehavior::STRICT_,
                               syncPrefetch());
  EXPECT_THROW(provider.getCredential(), CredentialException);
  EXPECT_EQ(server.requestCount(), 0u);
}

TEST(CredentialPathNetworkTest, RamRoleArnLegacyCtorReportsParamsAccessKey) {
  EnvGuard guard;
  clearCredentialEnv(guard);
  disableProxyForLocalhost(guard);

  MockHttpServer server;
  server.enqueue(200, ramCredentialsBody());
  ASSERT_TRUE(server.start());

  RamRoleArnProvider provider("akid", "aksecret", "acs:ram::100:role/demo",
                              "session", nullptr, 3600, "cn-hangzhou",
                              server.endpoint(), StaleValueBehavior::STRICT_,
                              syncPrefetch());
  EXPECT_EQ(provider.getCredential().getCredentialPath(), "p,a,r,t");
  EXPECT_EQ(server.requestCount(), 1u);
}

TEST(CredentialPathNetworkTest, RamRoleArnValidatesConstructorArguments) {
  auto inner = std::make_shared<AccessKeyProvider>(
      "akid", "aksecret", CredentialPath::SOURCE_ENV);
  EXPECT_THROW(RamRoleArnProvider(std::shared_ptr<Provider>(), "acs:ram::100:role/demo"),
               CredentialException);
  EXPECT_THROW(RamRoleArnProvider(inner, ""), CredentialException);
}

#endif // !_WIN32

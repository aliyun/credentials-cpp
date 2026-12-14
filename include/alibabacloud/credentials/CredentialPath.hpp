#ifndef ALIBABACLOUD_CREDENTIALS_CREDENTIALPATH_HPP_
#define ALIBABACLOUD_CREDENTIALS_CREDENTIALPATH_HPP_

#include <string>

#include <alibabacloud/credentials/Export.hpp>

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_PUSH

namespace AlibabaCloud {
namespace Credentials {

/**
 * @brief Helpers for the credential acquisition path reported with a
 * credential snapshot.
 *
 * The path is an ordered, comma separated code sequence (for example
 * "e,a,r,t") describing where the material came from, which actions were
 * applied and the final credential type. It travels with the same snapshot as
 * AccessKeyId/Secret/Token so an SDK can report it in the User-Agent "cp"
 * field without acquiring credentials a second time.
 *
 * Sources: p caller parameters, e environment variables, j JVM system
 * properties, s SDK profile, c CLI profile, i instance metadata, o OIDC file,
 * h HTTP credentials URI, x external process, m mixed material, u unknown.
 * Actions: f instance role, w OIDC exchange, r AssumeRole, l CloudSSO,
 * v OAuth, q RSA session key, g opaque upstream.
 * Types: a AK/SK, t STS, b Bearer, y RSA key pair.
 */
class ALIBABACLOUD_CREDENTIALS_EXPORT CredentialPath {
public:
  // Source codes
  static const std::string SOURCE_PARAMS;
  static const std::string SOURCE_ENV;
  static const std::string SOURCE_SYSTEM;
  static const std::string SOURCE_SDK;
  static const std::string SOURCE_CLI;
  static const std::string SOURCE_INSTANCE;
  static const std::string SOURCE_OIDC_FILE;
  static const std::string SOURCE_RSA_FILE;
  static const std::string SOURCE_URI;
  static const std::string SOURCE_EXTERNAL;
  static const std::string SOURCE_MATERIAL;
  static const std::string SOURCE_UNKNOWN;

  // Action codes
  static const std::string ACTION_INSTANCE_ROLE;
  static const std::string ACTION_OIDC;
  static const std::string ACTION_ASSUME_ROLE;
  static const std::string ACTION_CLOUD_SSO;
  static const std::string ACTION_OAUTH;
  static const std::string ACTION_RSA;
  static const std::string ACTION_OPAQUE;

  // Type codes
  static const std::string TYPE_AK;
  static const std::string TYPE_STS;
  static const std::string TYPE_BEARER;
  static const std::string TYPE_ID;
  static const std::string TYPE_RSA;

  /**
   * @brief Report where the material fields came from when a provider accepts
   * both explicit parameters and environment fallbacks.
   *
   * @param explicitCount number of fields read from caller parameters
   * @param envCount number of fields read from environment fallbacks
   * @return "p" when everything is explicit, "e" when everything came from
   *         the environment and "m" for mixed material
   */
  static std::string materialSource(int explicitCount, int envCount);

  /**
   * @brief Report the final material type of a snapshot. Only AK/SK and STS
   * are represented by CredentialModel.
   */
  static std::string materialTypeCode(const std::string &securityToken);

  /**
   * @brief Replace the source of an inner path with the outer source, keeping
   * the observed material and actions intact. Used by profile wrappers.
   */
  static std::string rewriteSource(const std::string &path,
                                   const std::string &source);

  /**
   * @brief Resolve the path of a profile wrapper whose inner provider did not
   * report one, falling back to "<source>,<type>".
   */
  static std::string fromProfile(const std::string &innerPath,
                                 const std::string &source,
                                 const std::string &securityToken);

  /**
   * @brief Append one action and the final credential type to an already
   * ordered path, preserving duplicates.
   */
  static std::string appendAction(const std::string &path,
                                  const std::string &action,
                                  const std::string &typeCode);
};

} // namespace Credentials
} // namespace AlibabaCloud

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_POP

#endif

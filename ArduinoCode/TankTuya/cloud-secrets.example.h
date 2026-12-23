#pragma once
// Copy privately to cloud-secrets.h. DO NOT commit credentials.
#define ENABLE_TANK_CLOUD 0
constexpr bool ALLOW_REMOTE_MOTOR = false; // Enable only under supervised unloaded bench test.
constexpr char CLOUD_SYNC_URL[] = "https://YOUR-WORKER.workers.dev/sync";
constexpr char CLOUD_DEVICE_TOKEN[] = "YOUR_PRIVATE_RANDOM_DEVICE_TOKEN";
// Use the CA root of the verified Worker TLS certificate chain; never use setInsecure().
constexpr char CLOUD_ROOT_CA[] = R"PEM(-----BEGIN CERTIFICATE-----
REPLACE_WITH_TRUSTED_CA_CERTIFICATE
-----END CERTIFICATE-----
)PEM";

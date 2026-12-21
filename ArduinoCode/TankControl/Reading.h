#pragma once
#include <math.h>
#include <string.h>
#include <cJSON.h>

// TankLocal /reading reports distance and depth in cm to one decimal place.
struct Reading {
  int level = -1, distanceMm = 0, depthMm = 0;
  bool parse(const char *body) {
    level = -1;
    cJSON *root = cJSON_ParseWithOpts(body, nullptr, true);
    if (!root) return false;
    auto get = [root](const char *key) {return cJSON_GetObjectItemCaseSensitive(root, key);};
    auto state=get("state"), pct=get("level"), dist=get("distance"), depth=get("depth");
    if (cJSON_IsString(state) && !strcmp(state->valuestring,"Live") &&
        cJSON_IsNumber(pct) && pct->valuedouble==pct->valueint &&
        pct->valueint>=0 && pct->valueint<=100 &&
        cJSON_IsNumber(dist) && dist->valuedouble>=25 && dist->valuedouble<=600 &&
        cJSON_IsNumber(depth) && depth->valuedouble>=0 && depth->valuedouble<=600) {
      level=pct->valueint;
      distanceMm=lround(dist->valuedouble*10);
      depthMm=lround(depth->valuedouble*10);
    }
    cJSON_Delete(root);
    return level>=0;
  }
};

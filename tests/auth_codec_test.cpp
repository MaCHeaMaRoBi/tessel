#include <cassert>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "auth_codec.h"

int main(void) {
    char id[128];
    assert(cfg_get_client_id(
        "# comment\n  client_id = \"11111111-2222-3333-4444-555555555555\"  \r\nother=1\n",
        id, sizeof(id)));
    assert(strcmp(id, "11111111-2222-3333-4444-555555555555") == 0);
    assert(!cfg_get_client_id("other=1\n", id, sizeof(id)));
    assert(!cfg_get_client_id("client_id=has space\n", id, sizeof(id)));

    char form[512] = "";
    form_add(form, sizeof(form), "client_id", "abc-123");
    form_add(form, sizeof(form), "scope", "XboxLive.signin offline_access");
    assert(strcmp(form, "client_id=abc-123&scope=XboxLive.signin%20offline_access") == 0);

    AuthDeviceCode dc;
    const char *dc_json =
        "{\"device_code\":\"DEV+CODE/1\",\"user_code\":\"ABCD-EFGH\","
        "\"verification_uri\":\"https://www.microsoft.com/link\","
        "\"expires_in\":900,\"interval\":5,\"message\":\"hi\"}";
    assert(dc_parse(dc_json, &dc));
    assert(strcmp(dc.device_code, "DEV+CODE/1") == 0);
    assert(strcmp(dc.user_code, "ABCD-EFGH") == 0);
    assert(strcmp(dc.verify_uri, "https://www.microsoft.com/link") == 0);
    assert(dc.interval == 5 && dc.expires_in == 900);
    assert(!dc_parse("{\"error\":\"invalid_client\"}", &dc));
    assert(dc_parse("{\"device_code\":\"d\",\"user_code\":\"u\",\"verification_uri\":\"v\"}", &dc));
    assert(dc.interval >= 2 && dc.expires_in == 900);

    char acc[8192], ref[8192];
    int exp = 0;
    assert(oauth_token_parse("{\"access_token\":\"AT\",\"refresh_token\":\"RT\",\"expires_in\":3600}",
                             acc, sizeof(acc), ref, sizeof(ref), &exp));
    assert(strcmp(acc, "AT") == 0 && strcmp(ref, "RT") == 0 && exp == 3600);
    assert(!oauth_token_parse("{\"access_token\":\"only\"}", acc, sizeof(acc), ref, sizeof(ref), &exp));

    char ecode[64];
    assert(oauth_error_parse("{\"error\":\"authorization_pending\"}", ecode, sizeof(ecode)));
    assert(strcmp(ecode, "authorization_pending") == 0);
    assert(!oauth_error_parse("{\"error_description\":\"x\"}", ecode, sizeof(ecode)));
    assert(ecode[0] == '\0');

    char *body = xbl_request_body("MS+TOKEN");
    assert(body && strstr(body, "\"RpsTicket\":\"d=MS+TOKEN\"") != NULL);
    assert(strstr(body, "\"SiteName\":\"user.auth.xboxlive.com\"") != NULL);
    free(body);

    body = xsts_request_body("XBLTOKEN");
    assert(body && strstr(body, "\"SandboxId\":\"RETAIL\"") != NULL);
    assert(strstr(body, "\"UserTokens\":[\"XBLTOKEN\"]") != NULL);
    assert(strstr(body, "rp://api.minecraftservices.com/") != NULL);
    free(body);

    body = mc_login_body("UHS1", "XSTS1");
    assert(body && strstr(body, "\"identityToken\":\"XBL3.0 x=UHS1;XSTS1\"") != NULL);
    free(body);

    char tok[8192], uhs[256];
    long long xerr = 7;
    assert(jwt_response_parse(
        "{\"Token\":\"JWT1\",\"DisplayClaims\":{\"xui\":[{\"uhs\":\"UH1\"}]}}",
        tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(strcmp(tok, "JWT1") == 0 && strcmp(uhs, "UH1") == 0 && xerr == 0);
    assert(!jwt_response_parse("{\"XErr\":2148916233}", NULL, 0, NULL, 0, &xerr));
    assert(xerr == 2148916233LL);

    assert(mc_token_parse("{\"access_token\":\"MCAT\"}", tok, sizeof(tok)));
    assert(strcmp(tok, "MCAT") == 0);
    assert(!mc_token_parse("{\"error\":\"x\"}", tok, sizeof(tok)));

    assert(mc_owns_game("{\"items\":[{\"name\":\"game_minecraft\"}]}"));
    assert(mc_owns_game("{\"items\":[{\"name\":\"product_minecraft\"}]}"));
    assert(!mc_owns_game("{\"items\":[{\"name\":\"game_minecraft_bedrock\"}]}"));
    assert(!mc_owns_game("{\"items\":[]}"));
    assert(!mc_owns_game("not json"));

    char name[64], pid[64];
    assert(mc_profile_parse("{\"id\":\"PID\",\"name\":\"Steve\"}", name, sizeof(name), pid, sizeof(pid)));
    assert(strcmp(name, "Steve") == 0 && strcmp(pid, "PID") == 0);
    assert(!mc_profile_parse("{\"error\":\"NOT_FOUND\"}", name, sizeof(name), pid, sizeof(pid)));

    assert(offline_name_valid("OfflinePlayer"));
    assert(offline_name_valid("Steve_123"));
    assert(offline_name_valid("A"));
    assert(offline_name_valid("abcdefghijklmnop")); // 16 chars
    assert(!offline_name_valid(""));
    assert(!offline_name_valid("abcdefghijklmnopq")); // 17 chars
    assert(!offline_name_valid("bad name"));
    assert(!offline_name_valid("bad-name"));
    assert(!offline_name_valid("bad.name"));
    assert(!offline_name_valid("caf\xC3\xA9"));

    printf("auth_codec self-check OK\n");
    return 0;
}

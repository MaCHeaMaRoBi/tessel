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

    // Realistic XSTS success fixture: token JWT punctuation and xui uhs are
    // copied, stale outputs cleared, and a previous XErr reset to zero.
    strcpy(tok, "STALE");
    strcpy(uhs, "STALE");
    xerr = 2148916233LL;
    const char *xsts_ok_json =
        "{\"IssueInstant\":\"2026-12-21T00:00:00.0000000Z\","
        "\"NotAfter\":\"2026-12-21T04:00:00.0000000Z\","
        "\"Token\":\"eyJhbGciOiJSUzI1NiIsImtpZCI6IjEifQ.eyJ4dWlkIjoiMjUzIn0.c2ln\","
        "\"DisplayClaims\":{\"xui\":[{\"uhs\":\"2535412345678901\"}]}}";
    assert(jwt_response_parse(xsts_ok_json, tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(strcmp(tok, "eyJhbGciOiJSUzI1NiIsImtpZCI6IjEifQ.eyJ4dWlkIjoiMjUzIn0.c2ln") == 0);
    assert(strcmp(uhs, "2535412345678901") == 0);
    assert(xerr == 0);

    // Realistic XSTS error fixture (child account): no Token/xui, numeric XErr.
    strcpy(tok, "STALE");
    strcpy(uhs, "STALE");
    xerr = 0;
    const char *xsts_xerr_json =
        "{\"Identity\":\"0\",\"XErr\":2148916238,\"Message\":\"\","
        "\"Redirect\":\"https://start.ui.xboxlive.com/Family\"}";
    assert(!jwt_response_parse(xsts_xerr_json, tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(xerr == 2148916238LL && tok[0] == '\0' && uhs[0] == '\0');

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
    assert(!offline_name_valid(NULL));

    // Config variants and truncation/NULL handling.
    assert(cfg_get_client_id("client_id=abc-no-newline", id, sizeof(id)));
    assert(strcmp(id, "abc-no-newline") == 0);
    assert(cfg_get_client_id("\tclient_id = \"Quoted-ID_1\"\t\r\n", id, sizeof(id)));
    assert(strcmp(id, "Quoted-ID_1") == 0);
    char tiny_id[3];
    assert(!cfg_get_client_id("client_id=abc\n", tiny_id, sizeof(tiny_id)));
    assert(!cfg_get_client_id(NULL, id, sizeof(id)));
    assert(!cfg_get_client_id("client_id=x", NULL, sizeof(id)));
    assert(!cfg_get_client_id("client_id=x", id, 0));
    assert(!cfg_get_client_id("# only a comment\n", id, sizeof(id)));
    assert(id[0] == '\0');

    // Malformed/unrelated client_id* lines are skipped; a later valid line works.
    assert(cfg_get_client_id("client_id_old=bad\nclient_id=real-id\n", id, sizeof(id)));
    assert(strcmp(id, "real-id") == 0);
    assert(cfg_get_client_id("client_id_backup_no_equals\nclient_id = good-id\n", id, sizeof(id)));
    assert(strcmp(id, "good-id") == 0);
    assert(!cfg_get_client_id("client_id only=bad\n", id, sizeof(id)));
    assert(id[0] == '\0');
    // Unbalanced quotes / empty quoted values are rejected.
    assert(!cfg_get_client_id("client_id=\"abc\n", id, sizeof(id)));
    assert(id[0] == '\0');
    assert(!cfg_get_client_id("client_id=abc\"\n", id, sizeof(id)));
    assert(!cfg_get_client_id("client_id=\"\"\n", id, sizeof(id)));
    assert(cfg_get_client_id("client_id=\"quoted-ok\"\n", id, sizeof(id)));
    assert(strcmp(id, "quoted-ok") == 0);

    // Form encoding, repeated fields, empty values and truncated buffers.
    char form2[128] = "";
    form_add(form2, sizeof(form2), "a", "b c&d=e/f");
    assert(strcmp(form2, "a=b%20c%26d%3De%2Ff") == 0);
    form_add(form2, sizeof(form2), "z", "~._-");
    assert(strcmp(form2, "a=b%20c%26d%3De%2Ff&z=~._-") == 0);
    char form3[32] = "";
    form_add(form3, sizeof(form3), "k", "");
    assert(strcmp(form3, "k=") == 0);
    form_add(form3, sizeof(form3), "k2", "");
    assert(strcmp(form3, "k=&k2=") == 0);
    char truncated[8] = "abc";
    form_add(truncated, sizeof(truncated), "key", "value");
    assert(strcmp(truncated, "abc") == 0);
    assert(memchr(truncated, '\0', sizeof(truncated)) != NULL);
    char tiny_form[4] = "ab";
    form_add(tiny_form, sizeof(tiny_form), "key", "val");
    assert(strcmp(tiny_form, "ab") == 0);
    char no_room[6] = "";
    form_add(no_room, sizeof(no_room), "longkey", "v");
    assert(no_room[0] == '\0');
    char trunc_val[8] = "";
    form_add(trunc_val, sizeof(trunc_val), "k", "abc def");
    assert(strcmp(trunc_val, "k=abc") == 0);
    assert(memchr(trunc_val, '\0', sizeof(trunc_val)) != NULL);
    char null_form[4] = "xy";
    form_add(null_form, sizeof(null_form), NULL, "v");
    form_add(null_form, sizeof(null_form), "k", NULL);
    assert(strcmp(null_form, "xy") == 0);

    // Malformed JSON / NULL parser inputs and outputs cleared on failure.
    AuthDeviceCode dc2;
    memset(&dc2, 'X', sizeof(dc2));
    assert(!dc_parse("not json", &dc2));
    assert(dc2.device_code[0] == '\0' && dc2.user_code[0] == '\0' &&
           dc2.verify_uri[0] == '\0' && dc2.interval == 0 && dc2.expires_in == 0);
    assert(!dc_parse(NULL, &dc2));
    assert(!dc_parse(dc_json, NULL));
    assert(!dc_parse("[]", &dc2));

    memset(acc, 'A', sizeof(acc));
    memset(ref, 'R', sizeof(ref));
    exp = 99;
    assert(!oauth_token_parse("{\"access_token\":\"only\"}", acc, sizeof(acc), ref, sizeof(ref), &exp));
    assert(acc[0] == '\0' && ref[0] == '\0' && exp == 0);
    assert(!oauth_token_parse(NULL, acc, sizeof(acc), ref, sizeof(ref), &exp));
    assert(!oauth_token_parse("not json", acc, sizeof(acc), ref, sizeof(ref), &exp));

    strcpy(ecode, "STALE");
    assert(!oauth_error_parse(NULL, ecode, sizeof(ecode)));
    assert(ecode[0] == '\0');
    strcpy(ecode, "STALE");
    assert(!oauth_error_parse("not json", ecode, sizeof(ecode)));
    assert(ecode[0] == '\0');

    // JWT responses require both Token and non-empty DisplayClaims.xui[0].uhs.
    strcpy(tok, "STALE");
    strcpy(uhs, "STALE");
    xerr = 7;
    assert(!jwt_response_parse("{\"Token\":\"T\"}", tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(tok[0] == '\0' && uhs[0] == '\0' && xerr == 0);
    strcpy(tok, "STALE");
    strcpy(uhs, "STALE");
    assert(!jwt_response_parse(
        "{\"Token\":\"T\",\"DisplayClaims\":{\"xui\":[]}}",
        tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(tok[0] == '\0' && uhs[0] == '\0');
    strcpy(tok, "STALE");
    strcpy(uhs, "STALE");
    assert(!jwt_response_parse(
        "{\"Token\":\"T\",\"DisplayClaims\":{\"xui\":[{\"uhs\":\"\"}]}}",
        tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(tok[0] == '\0' && uhs[0] == '\0');
    strcpy(tok, "STALE");
    strcpy(uhs, "STALE");
    xerr = 7;
    assert(!jwt_response_parse("{\"XErr\":2148916233}", tok, sizeof(tok), uhs, sizeof(uhs), &xerr));
    assert(xerr == 2148916233LL && tok[0] == '\0' && uhs[0] == '\0');
    assert(!jwt_response_parse(NULL, tok, sizeof(tok), uhs, sizeof(uhs), &xerr));

    strcpy(tok, "STALE");
    assert(!mc_token_parse("{\"error\":\"x\"}", tok, sizeof(tok)));
    assert(tok[0] == '\0');
    assert(!mc_token_parse(NULL, tok, sizeof(tok)));
    assert(!mc_owns_game(NULL));

    strcpy(name, "STALE");
    strcpy(pid, "STALE");
    assert(!mc_profile_parse("{\"name\":\"Steve\"}", name, sizeof(name), pid, sizeof(pid)));
    assert(name[0] == '\0' && pid[0] == '\0');
    strcpy(name, "STALE");
    strcpy(pid, "STALE");
    assert(!mc_profile_parse("not json", name, sizeof(name), pid, sizeof(pid)));
    assert(name[0] == '\0' && pid[0] == '\0');
    assert(!mc_profile_parse(NULL, name, sizeof(name), pid, sizeof(pid)));

    printf("auth_codec self-check OK\n");
    return 0;
}

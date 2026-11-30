// Small web page served by the bot to change its mood from a phone.
//
//   GET  /        control page
//   GET  /state   {"mood":"happy"}
//   POST /mood    form field `name` = neutral|happy|angry|sleepy|surprised|love
//   POST /show    form field `name` = clock|weather|christmas
//   POST /notify  form fields `text` and optional `kind` = done|attention

#pragma once

namespace web_control {

const char* const HOSTNAME = "deskbot"; // reachable as http://deskbot.local

// Starts the HTTP server. Call once WiFi is connected.
void begin();

// Serves pending requests. Call on every loop iteration.
void handle();

} // namespace web_control

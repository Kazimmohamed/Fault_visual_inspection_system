#line 1 "C:\\Users\\kazim\\OneDrive\\Documents\\Arduino\\ESP32_Inspection_System\\ESP32_Inspection_System\\web_server_module.h"
// ============================================================
//  web_server_module.h
//  WiFi connection + HTTP route registration + UI serving.
//  All HTML/CSS/JS lives in ui_page.h — not here.
// ============================================================

#pragma once

// Connect to WiFi and start the web server
void wifi_and_server_init();

// Call this in loop() — processes incoming HTTP requests
void server_handle_clients();

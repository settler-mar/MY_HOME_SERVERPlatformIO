class RequestMidleware : public RequestHandler {
public:
  RequestMidleware(WebServer::THandlerFunction fn) : _fn(fn) {}

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  bool canHandle(HTTPMethod requestMethod, const String& requestUri) override {
#else
  bool canHandle(HTTPMethod requestMethod, String requestUri) override {
#endif
    return true;
  }

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  bool canHandle(WebServer& server, HTTPMethod requestMethod, const String& requestUri) override {
    return true;
  }
#endif

#if ESP_ARDUINO_VERSION_MAJOR >= 3
  bool handle(WebServer& server, HTTPMethod requestMethod, const String& requestUri) override {
#else
  bool handle(WebServer& server, HTTPMethod requestMethod, String requestUri) override {
#endif
    _fn();
    return true;
  }

protected:
  WebServer::THandlerFunction _fn;
};

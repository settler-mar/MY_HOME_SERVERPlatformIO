class RequestMidleware : public RequestHandler {
public:
    RequestMidleware(WebServer::THandlerFunction fn): _fn(fn){}

    bool canHandle(HTTPMethod requestMethod, String requestUri) override  {
      return true;
    }

    bool handle(WebServer& server, HTTPMethod requestMethod, String requestUri) override {
      _fn();
      return true;
    }

protected:
    WebServer::THandlerFunction _fn;
};
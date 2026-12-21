const path = require('path');
const miniCss = require('mini-css-extract-plugin');

module.exports = {
  entry: './src/index.js',
  output: {
    path: path.resolve(__dirname, 'dist'),
    filename: 'main.js',
    chunkFilename: '[name].chunk.js?v=[contenthash:10]',
    publicPath: '/',
    // Remove stale chunks from prior builds so copies into data/ don't carry
    // orphans with content-hashed names (LittleFS rejects >31-char filenames).
    clean: true,
  },
  devServer: {
    host: '127.0.0.1',
    headers: {
      'Content-Security-Policy': "default-src 'self'; script-src 'self' 'unsafe-eval' 'unsafe-inline'; style-src 'self' 'unsafe-inline'; img-src 'self' data:; form-action 'self'; base-uri 'none'",
    },
    static: {
      directory: path.join(__dirname, 'public'),
      serveIndex: false,
    },
    setupMiddlewares(middlewares) {
      // Only the model may supply network settings. Never serve the original files.
      middlewares.unshift((req, res, next) => {
        let pathname;
        try {
          pathname = path.posix.resolve('/', decodeURIComponent(req.path));
        } catch {
          return res.sendStatus(400);
        }
        if (pathname === '/config' || pathname === '/wifi.json') return res.sendStatus(404);
        next();
      });
      return middlewares;
    },
    compress: true,
    port: 8080,
  },
  module: {
    rules: [
      {
        test: /\.js$/,
        use: 'babel-loader'
      },
      {
        test: /\.(s*)css$/,
        use: [
          miniCss.loader,
          {
            loader: "css-loader",
            options: {
              url: false,
            },
          },
          {
            loader: "sass-loader",
            options: {
            },
          },
        ],
      }
    ]
  },
  plugins: [
    new miniCss({
      filename: 'style.css',
    }),
  ]
};

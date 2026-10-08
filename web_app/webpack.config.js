const path = require('path');
const miniCss = require('mini-css-extract-plugin');

module.exports = {
  entry: './src/index.js',
  output: {
    path: path.resolve(__dirname, 'dist'),
    filename: 'main.js',
    chunkFilename: '[name].chunk.js',
    publicPath: '/',
    // Remove stale chunks from prior builds so copies into data/ don't carry
    // orphans with content-hashed names (LittleFS rejects >31-char filenames).
    clean: true,
  },
  devServer: {
    bonjour: true,
    // contentBase: path.join(__dirname, 'public'),
    static: {
      directory: path.join(__dirname, 'public'),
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

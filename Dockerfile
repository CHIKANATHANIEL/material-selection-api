FROM node:22-bookworm-slim

WORKDIR /app

# Install the C++ compiler and JSON library
RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ \
    nlohmann-json3-dev \
    && rm -rf /var/lib/apt/lists/*

# Install Node.js dependencies
COPY package*.json ./
RUN npm ci

# Copy the project files
COPY . .

# Compile the C++ material-selection program
RUN g++ -std=c++17 engine_api_service.cpp -o engine_api_service

# Start the Node.js API server
CMD ["node", "server.js"]
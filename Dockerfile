# Use official GCC image
FROM gcc:13

# Set working directory
WORKDIR /app

# Copy source code into the container
COPY . .

# Compile the program
RUN g++ -O2 -std=c++17 -o backtester main.cpp

# Default command (expects CSV file in container)
CMD ["./backtester"]

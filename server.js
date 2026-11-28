const express = require("express");
const cors = require("cors");
const { spawn } = require("child_process");
const path = require("path");

const app = express();
const PORT = 3000;

app.use(cors()); // Development only. Restrict this to your website's domain when deployed.
app.use(express.json());

app.post("/api/material-selection", (req, res) => {
  const executable = path.join(__dirname, "engine_api_service");

  const cpp = spawn(executable, [], { cwd: __dirname });
  let output = "";
  let errorOutput = "";

  cpp.stdout.on("data", (data) => {
    output += data.toString();
  });

  cpp.stderr.on("data", (data) => {
    errorOutput += data.toString();
  });

  cpp.on("error", (error) => {
    res.status(500).json({
      success: false,
      error: `Could not start the C++ program: ${error.message}`
    });
  });

  cpp.on("close", (code) => {
    if (res.headersSent) return;

    if (code !== 0) {
      return res.status(500).json({
        success: false,
        error: errorOutput || `C++ program exited with code ${code}`
      });
    }

    try {
      res.json(JSON.parse(output.trim()));
    } catch {
      res.status(500).json({
        success: false,
        error: "The C++ program did not return valid JSON.",
        output
      });
    }
  });

  cpp.stdin.write(JSON.stringify(req.body) + "\n");
  cpp.stdin.end();
});

app.listen(PORT, "0.0.0.0", () => {
  console.log(`Backend running on port ${PORT}`);
});
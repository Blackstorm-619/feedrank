import { loadEnv } from 'vite';
import { defineConfig } from 'vitest/config';
import react from '@vitejs/plugin-react';

// The app always calls the API under /api (see src/api/client.ts).
// In dev, Vite forwards /api/* to the C++ server and strips the prefix, so the
// browser sees a single origin and no CORS preflights are needed.
// In the composed stack (M9), nginx does the same job.
export default defineConfig(({ mode }) => {
  const env = loadEnv(mode, '.', '');
  const apiTarget = env.FEEDRANK_API_URL || 'http://localhost:8080';

  return {
    plugins: [react()],
    server: {
      port: 5173,
      strictPort: true,
      proxy: {
        '/api': {
          target: apiTarget,
          changeOrigin: true,
          rewrite: (path) => path.replace(/^\/api/, ''),
        },
      },
    },
    test: {
      environment: 'node',
    },
  };
});

import { fileURLToPath } from 'node:url';
import { defineConfig } from 'vitest/config';

const r = (p: string) => fileURLToPath(new URL(p, import.meta.url));

export default defineConfig({
  resolve: {
    alias: {
      '@vellum/schema': r('./packages/schema/src/index.ts'),
      '@vellum/core': r('./packages/core/src/index.ts'),
      '@vellum/canvas': r('./packages/canvas/src/index.ts'),
      '@vellum/export': r('./packages/export/src/index.ts'),
      '@vellum/mcp': r('./packages/mcp/src/index.ts'),
      '@vellum/ui': r('./packages/ui/src/index.tsx'),
    },
  },
  test: {
    include: ['tests/unit/**/*.test.ts'],
    environment: 'node',
    testTimeout: 30000,
  },
});

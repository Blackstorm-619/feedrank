/// <reference types="vite/client" />

interface ImportMetaEnv {
  /** Override the API base path (default "/api"). */
  readonly VITE_API_BASE?: string;
}

interface ImportMeta {
  readonly env: ImportMetaEnv;
}

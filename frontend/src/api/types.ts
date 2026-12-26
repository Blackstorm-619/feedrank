// Response shapes of the FeedRank REST API (see src/api.cpp in the backend).
// Timestamps are Unix seconds.

export interface Health {
  status: 'ok' | 'degraded';
  db: 'ok' | 'unreachable';
  dev_mode?: boolean;
}

export interface User {
  id: number;
  username: string;
  created_at: number;
}

export interface Post {
  id: number;
  user_id: number;
  username: string;
  content: string;
  created_at: number;
  likes_count: number;
  comments_count: number;
  /** (2*likes + 3*comments) / (1 + sqrt(age_hours)), computed server-side. */
  score: number;
  /** True when the request's viewer_id has liked this post. */
  liked_by_me: boolean;
}

/** A post as returned by GET /feed: 1-based position in the ranking. */
export interface FeedPost extends Post {
  rank: number;
}

export interface Comment {
  id: number;
  post_id: number;
  user_id: number;
  username: string;
  text: string;
  created_at: number;
}

export interface PostDetail extends Post {
  comments: Comment[];
}

export interface CreatedComment extends Comment {
  post_comments_count: number;
}

export interface LikeResult {
  post_id: number;
  liked: boolean;
  likes_count: number;
}

export interface DeleteResult {
  id: number;
  deleted: true;
}

export interface SeedSummary {
  users: number;
  posts: number;
  likes: number;
  comments: number;
}

/** Error codes the backend uses in {"error": {"code", "message"}}. */
export type ApiErrorCode =
  | 'bad_request'
  | 'validation_error'
  | 'not_found'
  | 'conflict'
  | 'forbidden'
  | 'internal'
  // Client-side only:
  | 'network'
  | 'http_error';

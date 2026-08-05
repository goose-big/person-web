/**
 * 博客个人资料管理
 * 存储头像URL、昵称、等级到 localStorage
 */

var BLOG_PROFILE_KEY = 'portfolio_blog_profile';

var defaultBlogProfile = {
  avatar: '',
  nickname: '嵌入式工程师',
  level: 99
};

function getBlogProfile() {
  var stored = safeLocalGet(BLOG_PROFILE_KEY);
  if (stored && typeof stored === 'object') {
    return stored;
  }
  return deepClone(defaultBlogProfile);
}

function saveBlogProfile(data) {
  return safeLocalSet(BLOG_PROFILE_KEY, data);
}

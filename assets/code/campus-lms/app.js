(function () {
  "use strict";

  const STORAGE_KEY = "campus-coursework-hub-v3";
  const app = document.getElementById("app");
  const toastRoot = document.getElementById("toast-root");
  const { createSeedState, toLocalISO } = window.CourseworkDemo;

  const ROLE_LABELS = {
    student: "学生",
    teacher: "教师",
    admin: "管理员",
  };

  const STATUS_LABELS = {
    submitted: "已提交",
    late: "迟交",
    graded: "已批阅",
    returned: "退回重交",
  };

  const RESOURCE_CATEGORIES = ["课程介绍", "课件", "实验指导", "参考资料", "作业模板"];
  const WEEK_NAMES = ["周日", "周一", "周二", "周三", "周四", "周五", "周六"];
  const TERM_PERIODS = ["1-2节", "3-4节", "5-6节", "7-8节"];

  let state = loadState();
  const uiState = {
    loginRole: "student",
    loginError: "",
    modal: null,
    assignmentFilter: "all",
    resubmitAssignmentId: null,
    submissionAssignmentId: "",
    resourceCourseFilter: "all",
  };

  bootstrap();

  function loadState() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (!raw) return createSeedState();
      const parsed = JSON.parse(raw);
      if (!parsed || parsed.version !== 3 || !Array.isArray(parsed.users)) {
        return createSeedState();
      }
      return parsed;
    } catch {
      return createSeedState();
    }
  }

  function persist() {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(state));
  }

  function bootstrap() {
    const params = new URLSearchParams(window.location.search);
    const demoRole = params.get("demo");
    if (demoRole && ROLE_LABELS[demoRole]) {
      const demoUser = state.users.find((user) => user.role === demoRole && user.status === "active");
      if (demoUser) {
        state.sessionUserId = demoUser.id;
        persist();
      }
    }

    const user = currentUser();
    if (user && (!location.hash || location.hash === "#")) {
      history.replaceState(null, "", `${location.pathname}${location.search}#/${user.role}/home`);
    }
    if (!user && location.hash && !location.hash.includes("login")) {
      history.replaceState(null, "", location.pathname + location.search);
    }
    render();
  }

  function currentUser() {
    return state.users.find((user) => user.id === state.sessionUserId) || null;
  }

  function currentRole() {
    return currentUser()?.role || null;
  }

  function saveState() {
    state.version = 3;
    persist();
  }

  function esc(value) {
    return String(value ?? "")
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;")
      .replace(/'/g, "&#039;");
  }

  function icon(name, className = "") {
    return `<svg class="icon ${className}" aria-hidden="true"><use href="#i-${name}"></use></svg>`;
  }

  function uid(prefix) {
    return `${prefix}${Date.now().toString(36).toUpperCase()}${Math.random()
      .toString(36)
      .slice(2, 5)
      .toUpperCase()}`;
  }

  function parseDate(value) {
    const date = new Date(value);
    return Number.isNaN(date.getTime()) ? null : date;
  }

  function formatDateTime(value) {
    const date = parseDate(value);
    if (!date) return "—";
    return new Intl.DateTimeFormat("zh-CN", {
      month: "numeric",
      day: "numeric",
      hour: "2-digit",
      minute: "2-digit",
      hour12: false,
    }).format(date);
  }

  function formatLongDate(value) {
    const date = parseDate(value);
    if (!date) return "—";
    return new Intl.DateTimeFormat("zh-CN", {
      year: "numeric",
      month: "long",
      day: "numeric",
      weekday: "short",
    }).format(date);
  }

  function formatDay(value) {
    const date = parseDate(value);
    if (!date) return { day: "—", month: "—" };
    return {
      day: String(date.getDate()).padStart(2, "0"),
      month: `${date.getMonth() + 1}月`,
    };
  }

  function relativeTime(value) {
    const date = parseDate(value);
    if (!date) return "—";
    const diff = Date.now() - date.getTime();
    if (diff < 0) return formatDateTime(value);
    const minute = 60 * 1000;
    const hour = 60 * minute;
    const day = 24 * hour;
    if (diff < minute) return "刚刚";
    if (diff < hour) return `${Math.floor(diff / minute)} 分钟前`;
    if (diff < day) return `${Math.floor(diff / hour)} 小时前`;
    if (diff < 7 * day) return `${Math.floor(diff / day)} 天前`;
    return new Intl.DateTimeFormat("zh-CN", { month: "numeric", day: "numeric" }).format(date);
  }

  function relativeDeadline(deadline) {
    const date = parseDate(deadline);
    if (!date) return { text: "时间待定", tone: "gray", expired: false };
    const diff = date.getTime() - Date.now();
    const absolute = Math.abs(diff);
    const hours = Math.ceil(absolute / (60 * 60 * 1000));
    const days = Math.ceil(absolute / (24 * 60 * 60 * 1000));
    const unit = absolute < 36 * 60 * 60 * 1000 ? `${hours} 小时` : `${days} 天`;
    if (diff < 0) return { text: `已截止 ${formatDateTime(deadline)}`, tone: "danger", expired: true };
    if (diff < 24 * 60 * 60 * 1000) return { text: `剩余 ${unit}`, tone: "warn", expired: false };
    return { text: `剩余 ${unit}`, tone: "", expired: false };
  }

  function greeting() {
    const hour = new Date().getHours();
    if (hour < 6) return "夜深了";
    if (hour < 12) return "上午好";
    if (hour < 14) return "中午好";
    if (hour < 18) return "下午好";
    return "晚上好";
  }

  function userById(id) {
    return state.users.find((user) => user.id === id) || null;
  }

  function courseById(id) {
    return state.courses.find((course) => course.id === id) || null;
  }

  function classById(id) {
    return state.classes.find((item) => item.id === id) || null;
  }

  function assignmentById(id) {
    return state.assignments.find((assignment) => assignment.id === id) || null;
  }

  function resourceById(id) {
    return state.resources.find((resource) => resource.id === id) || null;
  }

  function submissionById(id) {
    return state.submissions.find((submission) => submission.id === id) || null;
  }

  function submissionFor(assignmentId, studentId) {
    return state.submissions.find(
      (submission) =>
        submission.assignmentId === assignmentId && submission.studentId === studentId,
    );
  }

  function teacherCourses(teacherId) {
    return state.courses.filter((course) => course.teacherId === teacherId);
  }

  function studentCourses(student) {
    if (!student) return [];
    return state.courses.filter(
      (course) => course.classIds.includes(student.classId) || student.courseIds?.includes(course.id),
    );
  }

  function studentAssignments(student) {
    const ids = new Set(studentCourses(student).map((course) => course.id));
    return state.assignments
      .filter((assignment) => ids.has(assignment.courseId) && assignment.status === "published")
      .sort((a, b) => new Date(a.deadline) - new Date(b.deadline));
  }

  function unreadNotifications(userId) {
    return state.notifications.filter((item) => item.userId === userId && !item.read);
  }

  function activeAnnouncements(userRole = null) {
    const now = Date.now();
    return state.announcements
      .filter((item) => {
        const starts = new Date(item.startAt).getTime() <= now;
        const ends = !item.endAt || new Date(item.endAt).getTime() >= now;
        const audience = item.audience === "all" || !userRole || item.audience === userRole;
        return item.status === "published" && starts && ends && audience;
      })
      .sort((a, b) => new Date(b.startAt) - new Date(a.startAt));
  }

  function notify(userId, { type = "system", title, message, link = "" }) {
    if (!userId || !userById(userId)) return;
    state.notifications.unshift({
      id: uid("NT"),
      userId,
      type,
      title,
      message,
      link,
      createdAt: toLocalISO(new Date()),
      read: false,
    });
  }

  function addAudit(action, detail) {
    state.auditLogs.unshift({
      id: uid("LOG"),
      action,
      detail,
      userId: currentUser()?.id || "",
      createdAt: toLocalISO(new Date()),
    });
    state.auditLogs = state.auditLogs.slice(0, 80);
  }

  function showToast(message, type = "success") {
    const item = document.createElement("div");
    item.className = `toast ${type === "error" ? "error" : ""}`;
    item.innerHTML = `${icon(type === "error" ? "info" : "check")}<span>${esc(message)}</span>`;
    toastRoot.appendChild(item);
    window.setTimeout(() => item.remove(), 3200);
  }

  function navigate(path) {
    if (!path) return;
    const target = path.startsWith("#") ? path : `#/${path.replace(/^\/+/, "")}`;
    if (location.hash === target) {
      render();
      return;
    }
    location.hash = target;
  }

  function closeModal() {
    uiState.modal = null;
    render();
  }

  function setModal(modal) {
    uiState.modal = modal;
    render();
  }

  function routeContext() {
    const raw = location.hash.replace(/^#\/?/, "");
    const [pathPart, queryPart = ""] = raw.split("?");
    const segments = pathPart.split("/").filter(Boolean);
    return {
      segments,
      params: new URLSearchParams(queryPart),
    };
  }

  function currentPage() {
    const user = currentUser();
    if (!user) return { role: null, page: "login", id: null, params: new URLSearchParams() };
    const { segments, params } = routeContext();
    if (segments[0] !== user.role) return { role: user.role, page: "home", id: null, params };
    return {
      role: user.role,
      page: segments[1] || "home",
      id: segments[2] || null,
      params,
    };
  }

  function statusBadge(status) {
    const cls =
      status === "graded"
        ? ""
        : status === "returned" || status === "late"
          ? "danger"
          : status === "submitted"
            ? "blue"
            : "gray";
    return `<span class="badge ${cls}">${esc(STATUS_LABELS[status] || status)}</span>`;
  }

  function assignmentBadge(assignment, student) {
    const submission = submissionFor(assignment.id, student.id);
    if (submission) return statusBadge(submission.status);
    const deadline = relativeDeadline(assignment.deadline);
    if (deadline.expired) return `<span class="badge gray">已截止</span>`;
    if (deadline.tone === "warn") return `<span class="badge warn">即将截止</span>`;
    return `<span class="badge blue">待提交</span>`;
  }

  function emptyState(text, iconName = "clipboard") {
    return `<div class="empty-state"><div>${icon(iconName)}<p>${esc(text)}</p></div></div>`;
  }

  function roleNavItems(role, unread = 0) {
    if (role === "student") {
      return [
        { key: "home", label: "首页", icon: "home", path: "#/student/home" },
        { key: "courses", label: "我的课程", icon: "book", path: "#/student/courses" },
        { key: "assignments", label: "作业中心", icon: "clipboard", path: "#/student/assignments" },
        { key: "resources", label: "教学资料", icon: "folder", path: "#/student/resources" },
        { key: "grades", label: "成绩中心", icon: "chart", path: "#/student/grades" },
        { key: "questions", label: "答疑互助", icon: "message", path: "#/student/questions" },
        { key: "messages", label: "通知消息", icon: "bell", path: "#/student/messages", count: unread },
        { key: "profile", label: "个人中心", icon: "user", path: "#/student/profile" },
      ];
    }
    if (role === "teacher") {
      return [
        { key: "home", label: "教学工作台", icon: "home", path: "#/teacher/home" },
        { key: "courses", label: "课程管理", icon: "book", path: "#/teacher/courses" },
        { key: "assignments", label: "作业管理", icon: "clipboard", path: "#/teacher/assignments" },
        {
          key: "submissions",
          label: "提交与批阅",
          icon: "check",
          path: "#/teacher/submissions",
        },
        { key: "resources", label: "教学资源", icon: "folder", path: "#/teacher/resources" },
        { key: "questions", label: "课程答疑", icon: "message", path: "#/teacher/questions" },
        { key: "analytics", label: "学情分析", icon: "chart", path: "#/teacher/analytics" },
        { key: "messages", label: "通知消息", icon: "bell", path: "#/teacher/messages", count: unread },
        { key: "profile", label: "个人中心", icon: "user", path: "#/teacher/profile" },
      ];
    }
    return [
      { key: "home", label: "管理概览", icon: "home", path: "#/admin/home" },
      { key: "users", label: "用户与权限", icon: "users", path: "#/admin/users" },
      { key: "classes", label: "班级管理", icon: "grid", path: "#/admin/classes" },
      { key: "announcements", label: "系统公告", icon: "bell", path: "#/admin/announcements" },
      { key: "settings", label: "系统设置", icon: "settings", path: "#/admin/settings" },
      { key: "messages", label: "通知消息", icon: "message", path: "#/admin/messages", count: unread },
      { key: "profile", label: "个人中心", icon: "user", path: "#/admin/profile" },
    ];
  }

  function pageMeta(role, page) {
    const common = {
      messages: ["通知消息", "查看系统提醒、批阅反馈与课程动态"],
      profile: ["个人中心", "管理个人资料与平台偏好"],
    };
    const meta = {
      student: {
        home: ["首页", "连接课程、作业与校园学习服务"],
        courses: ["我的课程", "查看本学期课程与学习任务"],
        assignments: ["作业中心", "集中查看待完成、已提交与已批阅作业"],
        resources: ["教学资料", "浏览并阅读对应课程公开资料"],
        grades: ["成绩中心", "查看课程成绩、作业反馈与学分绩点"],
        questions: ["答疑互助", "围绕具体课程和作业向教师提问"],
        ...common,
      },
      teacher: {
        home: ["教学工作台", "掌握课程、提交与待批阅任务"],
        courses: ["课程管理", "维护所授课程、班级与教学大纲"],
        assignments: ["作业管理", "发布作业、跟踪提交并进入批阅"],
        submissions: ["提交与批阅", "查看班级提交情况并给出成绩反馈"],
        resources: ["教学资源", "分类管理课件、实验指导与参考资料"],
        questions: ["课程答疑", "回复学生问题并置顶共性问题"],
        analytics: ["学情分析", "识别迟交、缺交与成绩波动风险"],
        ...common,
      },
      admin: {
        home: ["管理概览", "掌握平台账号、班级与公告运行状态"],
        users: ["用户与权限", "维护教师、学生与管理员账号"],
        classes: ["班级管理", "维护教学班级与归属信息"],
        announcements: ["系统公告", "发布、编辑、下架与定时生效"],
        settings: ["系统设置", "配置学校、学期与上传安全策略"],
        ...common,
      },
    };
    if (page === "assignment-new") return ["发布作业", "设置要求、截止时间与提交形式"];
    if (page === "assignment-edit") return ["编辑作业", "调整作业内容与提交设置"];
    if (page === "grade") return ["作业批阅", "评分、填写评语与退回重交"];
    if (page === "resource-new") return ["发布教学资料", "设置分类、版本与班级可见范围"];
    if (page === "course") return ["课程详情", "查看课程任务、资料与互动信息"];
    if (page === "assignment") return ["作业详情", "查看要求、提交状态与教师反馈"];
    if (page === "resource") return ["资料阅读", "在平台内阅读课程教学资料"];
    if (page === "academic") return ["学业信息", "查看本学期课表、考试与学分信息"];
    return meta[role]?.[page] || ["校园课业通", ""];
  }

  function render() {
    const user = currentUser();
    if (!user) {
      app.innerHTML = renderLogin();
      return;
    }

    const route = currentPage();
    const meta = pageMeta(user.role, route.page);
    const content = renderRoute(route);
    const unread = unreadNotifications(user.id).length;
    const navItems = roleNavItems(user.role, unread);
    const activeKey =
      route.page === "course"
        ? "courses"
        : route.page === "assignment" || route.page.startsWith("assignment-")
          ? "assignments"
          : route.page === "grade"
            ? "submissions"
            : route.page === "resource" || route.page === "resource-new"
              ? "resources"
              : route.page === "academic"
                ? "profile"
                : route.page;

    app.innerHTML = `
      <div class="app-shell">
        ${renderSidebar(user, navItems, activeKey)}
        <section class="main-shell">
          ${renderMobileHeader(user, unread)}
          <header class="topbar">
            <div class="topbar-title">
              <h2>${esc(meta[0])}</h2>
              <p>${esc(meta[1])}</p>
            </div>
            <div class="topbar-actions">
              <span class="demo-pill"><span class="dot"></span>本地演示环境</span>
              <button class="icon-btn" type="button" data-route="#/${user.role}/messages" aria-label="通知消息">
                ${icon("bell")}
              </button>
              <button class="topbar-avatar" type="button" data-route="#/${user.role}/profile">
                <span class="avatar sm">${esc(user.name.slice(-1))}</span>
                <strong>${esc(user.name)}</strong>
              </button>
            </div>
          </header>
          <main class="main-content">${content}</main>
          ${renderBottomNav(navItems, activeKey)}
        </section>
      </div>
      ${renderModal()}
    `;
  }

  function renderSidebar(user, navItems, activeKey) {
    const unread = unreadNotifications(user.id).length;
    return `
      <aside class="sidebar">
        <div class="brand">
          <div class="brand-mark"><span>课</span></div>
          <div class="brand-copy">
            <strong>校园课业通</strong>
            <span>Coursework Hub</span>
          </div>
        </div>
        <div class="nav-label">工作空间</div>
        <nav class="side-nav" aria-label="主导航">
          ${navItems
            .map(
              (item) => `
                <a class="nav-link ${activeKey === item.key ? "active" : ""}" href="${item.path}" title="${item.label}">
                  ${icon(item.icon)}
                  <span>${esc(item.label)}</span>
                  ${item.count ? `<span class="nav-count">${Math.min(item.count, 99)}</span>` : ""}
                </a>
              `,
            )
            .join("")}
        </nav>
        <div class="sidebar-footer">
          <div class="role-card">
            <span class="avatar">${esc(user.name.slice(-1))}</span>
            <div class="role-card-copy">
              <strong>${esc(user.name)}</strong>
              <span>${ROLE_LABELS[user.role]} · ${esc(user.department || "校园课业通")}</span>
            </div>
            <button class="icon-btn logout-btn" type="button" data-action="logout" title="退出登录">
              ${icon("logout")}
            </button>
          </div>
        </div>
      </aside>
    `;
  }

  function renderMobileHeader(user, unread) {
    return `
      <header class="mobile-header">
        <button class="mobile-brand" type="button" data-route="#/${user.role}/home">
          <div class="brand-mark"><span>课</span></div>
          <div>
            <strong>校园课业通</strong>
            <span>${esc(state.settings.term)}</span>
          </div>
        </button>
        <div class="mobile-header-actions">
          <button class="icon-btn" type="button" data-route="#/${user.role}/messages" aria-label="通知消息">
            ${icon("bell")}
            ${unread ? `<span class="unread-badge">${unread > 9 ? "9+" : unread}</span>` : ""}
          </button>
          <button class="avatar sm" type="button" data-route="#/${user.role}/profile">
            ${esc(user.name.slice(-1))}
          </button>
        </div>
      </header>
    `;
  }

  function renderBottomNav(items, activeKey) {
    if (currentRole() === "student") {
      const selected = [
        items.find((item) => item.key === "home"),
        items.find((item) => item.key === "courses"),
        items.find((item) => item.key === "assignments"),
        items.find((item) => item.key === "messages"),
        items.find((item) => item.key === "profile"),
      ];
      return renderBottomLinks(selected, activeKey);
    }
    if (currentRole() === "teacher") {
      const selected = [
        items.find((item) => item.key === "home"),
        items.find((item) => item.key === "assignments"),
        items.find((item) => item.key === "submissions"),
        items.find((item) => item.key === "messages"),
        items.find((item) => item.key === "profile"),
      ];
      return renderBottomLinks(selected, activeKey);
    }
    const selected = [
      items.find((item) => item.key === "home"),
      items.find((item) => item.key === "users"),
      items.find((item) => item.key === "announcements"),
      items.find((item) => item.key === "messages"),
      items.find((item) => item.key === "profile"),
    ];
    return renderBottomLinks(selected, activeKey);
  }

  function renderBottomLinks(items, activeKey) {
    return `
      <nav class="mobile-bottom-nav" style="--nav-count:${items.length}" aria-label="移动端主导航">
        ${items
          .filter(Boolean)
          .map(
            (item) => `
              <a class="bottom-link ${activeKey === item.key ? "active" : ""}" href="${item.path}">
                ${icon(item.icon)}
                <span>${esc(item.label.replace("中心", "").replace("教学", "").replace("课程", ""))}</span>
              </a>
            `,
          )
          .join("")}
      </nav>
    `;
  }

  function renderRoute(route) {
    if (route.role === "student") {
      if (route.page === "home") return renderStudentHome();
      if (route.page === "courses") return renderCoursesPage();
      if (route.page === "course") return renderCourseDetail(route.id);
      if (route.page === "assignments") return renderAssignmentsPage();
      if (route.page === "assignment") return renderStudentAssignmentDetail(route.id);
      if (route.page === "resources") return renderResourcesPage();
      if (route.page === "resource") return renderResourceReader(route.id);
      if (route.page === "grades") return renderGradesPage();
      if (route.page === "questions") return renderQuestionsPage();
      if (route.page === "messages") return renderMessagesPage();
      if (route.page === "profile") return renderProfilePage();
      if (route.page === "academic") return renderAcademicPage();
    }

    if (route.role === "teacher") {
      if (route.page === "home") return renderTeacherHome();
      if (route.page === "courses") return renderCoursesPage();
      if (route.page === "course") return renderCourseDetail(route.id);
      if (route.page === "assignments") return renderAssignmentsPage();
      if (route.page === "assignment-new") return renderAssignmentForm();
      if (route.page === "assignment-edit") return renderAssignmentForm(route.id);
      if (route.page === "submissions") return renderSubmissionsPage(route.params);
      if (route.page === "grade") return renderGradePage(route.id);
      if (route.page === "resources") return renderResourcesPage();
      if (route.page === "resource-new") return renderResourceForm();
      if (route.page === "questions") return renderQuestionsPage();
      if (route.page === "analytics") return renderAnalyticsPage();
      if (route.page === "messages") return renderMessagesPage();
      if (route.page === "profile") return renderProfilePage();
    }

    if (route.role === "admin") {
      if (route.page === "home") return renderAdminHome();
      if (route.page === "users") return renderUsersPage();
      if (route.page === "classes") return renderClassesPage();
      if (route.page === "announcements") return renderAnnouncementsPage();
      if (route.page === "settings") return renderSettingsPage();
      if (route.page === "messages") return renderMessagesPage();
      if (route.page === "profile") return renderProfilePage();
    }

    return emptyState("页面不存在或你没有访问权限。");
  }

  function renderLogin() {
    const accounts = {
      student: {
        id: "S202301001",
        name: "林晓",
        hint: "软件工程2023-1班",
      },
      teacher: {
        id: "T2023001",
        name: "陈思远",
        hint: "计算机科学与工程学院",
      },
      admin: {
        id: "ADMIN001",
        name: "系统管理员",
        hint: "教务处",
      },
    };
    const selected = accounts[uiState.loginRole] || accounts.student;
    return `
      <div class="login-page">
        <section class="login-visual">
          <div class="login-brand">
            <div class="brand-mark"><span>课</span></div>
            <div>
              <strong>校园课业通</strong>
              <span>COURSEWORK HUB</span>
            </div>
          </div>
          <div class="login-visual-copy">
            <span class="login-kicker">${icon("star")} 面向校内课程教学的一体化空间</span>
            <h1>让每一次提交，<br />都得到<span>清晰的回应。</span></h1>
            <p>从教师发布作业到学生提交、批阅反馈与学情预警，把分散在群聊和邮箱中的课业信息连接起来。</p>
            <div class="login-features">
              <span class="login-feature">${icon("clipboard")} 作业全流程</span>
              <span class="login-feature">${icon("folder")} 教学资料</span>
              <span class="login-feature">${icon("chart")} 学情分析</span>
              <span class="login-feature">${icon("message")} 课程答疑</span>
            </div>
          </div>
          <div class="login-visual-footer">
            <span>限校内教学使用 · 演示数据已脱敏</span>
            <div class="login-mini-board" aria-hidden="true">
              <span></span><span></span><span></span><span></span><span></span>
            </div>
          </div>
        </section>
        <section class="login-panel">
          <div class="login-card">
            <div class="login-mobile-brand">
              <div class="brand-mark"><span>课</span></div>
              <div>
                <strong>校园课业通</strong>
                <span>${esc(state.settings.schoolName)} · 教学辅助平台</span>
              </div>
            </div>
            <div class="login-card-head">
              <div class="eyebrow">WELCOME BACK</div>
              <h2>登录课程空间</h2>
              <p>选择演示角色，使用本地虚构账号体验完整流程。</p>
            </div>
            <div class="role-tabs" role="tablist" aria-label="演示角色">
              ${["student", "teacher", "admin"]
                .map(
                  (role) => `
                    <button class="role-tab ${uiState.loginRole === role ? "active" : ""}" type="button"
                      data-action="login-role" data-role="${role}" role="tab"
                      aria-selected="${uiState.loginRole === role}">
                      ${ROLE_LABELS[role]}
                    </button>
                  `,
                )
                .join("")}
            </div>
            <form class="login-form" data-form="login" novalidate>
              <div class="field">
                <label for="login-id">账号 / 学工号</label>
                <div class="input-wrap">
                  ${icon("user")}
                  <input class="input" id="login-id" name="userId" value="${esc(selected.id)}"
                    autocomplete="username" required />
                </div>
              </div>
              <div class="field">
                <label for="login-password">登录密码</label>
                <div class="input-wrap">
                  ${icon("lock")}
                  <input class="input" id="login-password" name="password" type="password"
                    value="123456" autocomplete="current-password" required />
                  <button class="icon-btn plain password-toggle" type="button" data-action="toggle-password"
                    aria-label="显示或隐藏密码">${icon("eye")}</button>
                </div>
              </div>
              <div class="login-meta">
                <label class="checkbox"><input type="checkbox" checked /> 保持本次登录状态</label>
                <span>演示密码：123456</span>
              </div>
              ${uiState.loginError ? `<div class="field-error">${esc(uiState.loginError)}</div>` : ""}
              <button class="btn lg full" type="submit">进入${ROLE_LABELS[uiState.loginRole]}空间</button>
            </form>
            <div class="shortcut-card">
              <div class="shortcut-card-head">
                <span>当前演示账号</span>
                <span>${esc(selected.hint)}</span>
              </div>
              <p>${esc(selected.name)}，系统已准备课程、作业、资料与通知数据。</p>
              <span class="shortcut-id">${esc(selected.id)}</span>
            </div>
            <p class="login-footnote">
              本平台为课程作业原型，使用虚构人物和脱敏教学数据。<br />
              设计参考移动端校园应用交互，不连接真实教务系统。
            </p>
          </div>
        </section>
      </div>
    `;
  }

  function pageHead(title, description, action = "") {
    return `
      <div class="page-head">
        <div class="page-head-copy">
          <h1>${esc(title)}</h1>
          <p>${esc(description)}</p>
        </div>
        ${action}
      </div>
    `;
  }

  function breadcrumb(items) {
    return `
      <div class="breadcrumb">
        ${items
          .map(
            (item, index) => `
              ${index ? icon("arrow") : ""}
              ${item.path ? `<button type="button" data-route="${item.path}">${esc(item.label)}</button>` : `<span>${esc(item.label)}</span>`}
            `,
          )
          .join("")}
      </div>
    `;
  }

  // Student dashboard
  function renderStudentHome() {
    const user = currentUser();
    const courses = studentCourses(user);
    const assignments = studentAssignments(user);
    const pending = assignments.filter((assignment) => {
      const submission = submissionFor(assignment.id, user.id);
      return !submission || submission.status === "returned";
    });
    const completed = assignments.filter((assignment) => {
      const submission = submissionFor(assignment.id, user.id);
      return submission && ["submitted", "late", "graded"].includes(submission.status);
    });
    const announcements = activeAnnouncements("student");
    const today = new Date().getDay();
    const scheduleToday = state.academic.schedule.filter((item) => item.day === today);
    const nextSchedule =
      scheduleToday.length > 0
        ? scheduleToday
        : [1, 2, 3, 4, 5]
            .map((offset) => (today + offset) % 7)
            .map((day) => state.academic.schedule.find((item) => item.day === day))
            .filter(Boolean)
            .slice(0, 2);

    return `
      <section class="home-hero">
        <div class="hero-copy">
          <div class="hero-eyebrow">
            ${esc(formatLongDate(new Date().toISOString()))}
            <span>${esc(state.settings.term)}</span>
          </div>
          <h1>${greeting()}，${esc(user.name)} <small>今天也稳稳推进</small></h1>
          <p>你有 ${pending.length} 项作业待处理，${unreadNotifications(user.id).length} 条消息待查看。课程资料与教师反馈都已汇集在这里。</p>
          <div class="hero-actions">
            <button class="btn" type="button" data-route="#/student/assignments">处理待办</button>
            <button class="btn secondary" type="button" data-route="#/student/academic">查看本周课表</button>
          </div>
        </div>
        <div class="hero-summary">
          <div class="hero-summary-item"><strong>${courses.length}</strong><span>本学期课程</span></div>
          <div class="hero-summary-item"><strong>${pending.length}</strong><span>待完成作业</span></div>
          <div class="hero-summary-item"><strong>${completed.length}</strong><span>已完成任务</span></div>
        </div>
      </section>

      <section class="quick-section">
        <div class="section-heading"><h2>常用服务</h2><span class="muted" style="font-size:11px">一站式课程学习入口</span></div>
        <div class="service-grid">
          ${serviceTile("clipboard", "作业提交", "#/student/assignments")}
          ${serviceTile("calendar", "我的课表", "#/student/academic")}
          ${serviceTile("folder", "教学资料", "#/student/resources")}
          ${serviceTile("chart", "成绩查询", "#/student/grades")}
          ${serviceTile("message", "答疑互动", "#/student/questions")}
          ${serviceTile("bell", "通知消息", "#/student/messages")}
        </div>
      </section>

      <div class="home-grid">
        <div class="stack">
          <section class="panel">
            <div class="panel-head">
              <div><h3>待办作业</h3><p>按截止时间由近到远排列</p></div>
              <button class="panel-link" type="button" data-route="#/student/assignments">全部 ${icon("arrow")}</button>
            </div>
            <div class="todo-list">
              ${
                pending.length
                  ? pending
                      .slice(0, 4)
                      .map((assignment) => {
                        const course = courseById(assignment.courseId);
                        const deadline = relativeDeadline(assignment.deadline);
                        const submission = submissionFor(assignment.id, user.id);
                        return `
                          <button class="todo-item" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                            type="button" data-route="#/student/assignment/${assignment.id}">
                            <span class="todo-marker ${deadline.tone}"></span>
                            <span class="todo-copy">
                              <strong>${esc(assignment.title)}</strong>
                              <span>${esc(course?.name || "课程")} · ${esc(deadline.text)}</span>
                            </span>
                            <span class="todo-side">${submission?.status === "returned" ? '<span class="badge danger">待重交</span>' : '<span class="badge warn">去完成</span>'}</span>
                          </button>
                        `;
                      })
                      .join("")
                  : emptyState("所有作业都已处理，保持这个节奏。", "check")
              }
            </div>
          </section>

          <section class="panel">
            <div class="panel-head">
              <div><h3>最近课程</h3><p>进入课程查看作业、资料与讨论</p></div>
              <button class="panel-link" type="button" data-route="#/student/courses">全部 ${icon("arrow")}</button>
            </div>
            <div class="course-mini-list">
              ${courses
                .slice(0, 3)
                .map(
                  (course) => `
                    <button class="course-mini-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-route="#/student/course/${course.id}">
                      <span class="course-symbol" style="--course-tint:${course.tint};--course-color:${course.color};width:40px;height:40px;border-radius:12px;font-size:12px">${esc(course.shortName)}</span>
                      <span class="course-mini-copy">
                        <strong>${esc(course.name)}</strong>
                        <span>${esc(course.schedule)} · ${esc(course.room)}</span>
                      </span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("")}
            </div>
          </section>
        </div>

        <aside class="stack">
          <section class="panel today-card">
            <span class="today-date">${esc(WEEK_NAMES[today])} · 课程安排</span>
            <h3>${scheduleToday.length ? "今日课程" : "接下来的课程"}</h3>
            <div class="schedule-stack">
              ${
                nextSchedule.length
                  ? nextSchedule
                      .map((item) => {
                        const course = courseById(item.courseId);
                        return `
                          <div class="schedule-item">
                            <div class="schedule-time">${esc(item.time)}<br />${esc(item.period)}</div>
                            <div class="schedule-info"><strong>${esc(course?.name || "课程")}</strong><span>${esc(item.room)}</span></div>
                          </div>
                        `;
                      })
                      .join("")
                  : emptyState("今天没有课程安排。", "calendar")
              }
            </div>
          </section>

          <section class="panel">
            <div class="panel-head">
              <div><h3>校园公告</h3><p>教学与系统通知</p></div>
              <button class="panel-link" type="button" data-route="#/student/messages">更多 ${icon("arrow")}</button>
            </div>
            <div class="notice-list">
              ${announcements
                .slice(0, 3)
                .map(
                  (item) => `
                    <button class="notice-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-action="open-announcement" data-id="${item.id}">
                      <span class="notice-dot"></span>
                      <span class="notice-copy"><strong>${esc(item.title)}</strong><span>${relativeTime(item.startAt)}</span></span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("") || emptyState("暂无有效公告。", "bell")}
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  function serviceTile(iconName, label, path) {
    return `<button class="service-tile" type="button" data-route="${path}">
      <span class="service-icon">${icon(iconName)}</span><span>${esc(label)}</span>
    </button>`;
  }

  // Teacher dashboard
  function renderTeacherHome() {
    const user = currentUser();
    const courses = teacherCourses(user.id);
    const courseIds = new Set(courses.map((course) => course.id));
    const assignments = state.assignments.filter((assignment) => courseIds.has(assignment.courseId));
    const assignmentIds = new Set(assignments.map((assignment) => assignment.id));
    const submissions = state.submissions.filter((item) => assignmentIds.has(item.assignmentId));
    const pending = submissions.filter((item) => ["submitted", "late"].includes(item.status));
    const students = state.users.filter(
      (item) =>
        item.role === "student" &&
        courses.some((course) => course.classIds.includes(item.classId)),
    );
    const classes = state.classes.filter((item) => item.teacherId === user.id);
    const active = activeAnnouncements("teacher");

    return `
      <section class="home-hero">
        <div class="hero-copy">
          <div class="hero-eyebrow">${esc(formatLongDate(new Date().toISOString()))}<span>教学工作台</span></div>
          <h1>${greeting()}，${esc(user.name)}老师</h1>
          <p>今天有 ${pending.length} 份作业等待批阅。你的课程覆盖 ${classes.length} 个教学班、${students.length} 名演示学生。</p>
          <div class="hero-actions">
            <button class="btn" type="button" data-route="#/teacher/assignment-new">${icon("plus")} 发布作业</button>
            <button class="btn secondary" type="button" data-route="#/teacher/submissions">进入批阅中心</button>
          </div>
        </div>
        <div class="hero-summary">
          <div class="hero-summary-item"><strong>${courses.length}</strong><span>授课课程</span></div>
          <div class="hero-summary-item"><strong>${pending.length}</strong><span>待批阅</span></div>
          <div class="hero-summary-item"><strong>${assignments.length}</strong><span>已发布作业</span></div>
        </div>
      </section>

      <section class="quick-section">
        <div class="section-heading"><h2>教学快捷入口</h2><span class="muted" style="font-size:11px">常用操作控制在三步内</span></div>
        <div class="service-grid">
          ${serviceTile("plus", "发布作业", "#/teacher/assignment-new")}
          ${serviceTile("check", "作业批阅", "#/teacher/submissions")}
          ${serviceTile("upload", "上传资料", "#/teacher/resource-new")}
          ${serviceTile("chart", "学情分析", "#/teacher/analytics")}
          ${serviceTile("message", "课程答疑", "#/teacher/questions")}
          ${serviceTile("book", "课程管理", "#/teacher/courses")}
        </div>
      </section>

      <div class="home-grid">
        <div class="stack">
          <section class="panel">
            <div class="panel-head">
              <div><h3>待批阅作业</h3><p>优先处理已提交和迟交内容</p></div>
              <button class="panel-link" type="button" data-route="#/teacher/submissions">全部 ${icon("arrow")}</button>
            </div>
            <div class="todo-list">
              ${
                pending.length
                  ? pending
                      .slice(0, 5)
                      .map((submission) => {
                        const assignment = assignmentById(submission.assignmentId);
                        const student = userById(submission.studentId);
                        return `
                          <button class="todo-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                            data-route="#/teacher/grade/${submission.id}">
                            <span class="avatar sm ${submission.status === "late" ? "orange" : ""}">${esc(student?.name.slice(-1) || "?")}</span>
                            <span class="todo-copy">
                              <strong>${esc(student?.name || "学生")} · ${esc(assignment?.title || "作业")}</strong>
                              <span>${relativeTime(submission.submittedAt)}提交 · ${STATUS_LABELS[submission.status]}</span>
                            </span>
                            <span class="todo-side">${statusBadge(submission.status)}</span>
                          </button>
                        `;
                      })
                      .join("")
                  : emptyState("当前没有待批阅提交。", "check")
              }
            </div>
          </section>

          <section class="panel">
            <div class="panel-head">
              <div><h3>授课课程</h3><p>快速查看任务与班级</p></div>
              <button class="panel-link" type="button" data-route="#/teacher/courses">全部 ${icon("arrow")}</button>
            </div>
            <div class="course-mini-list">
              ${courses
                .map(
                  (course) => `
                    <button class="course-mini-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-route="#/teacher/course/${course.id}">
                      <span class="course-symbol" style="--course-tint:${course.tint};--course-color:${course.color};width:40px;height:40px;border-radius:12px;font-size:12px">${esc(course.shortName)}</span>
                      <span class="course-mini-copy">
                        <strong>${esc(course.name)}</strong>
                        <span>${course.classIds.map((id) => classById(id)?.name).filter(Boolean).join("、")}</span>
                      </span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("")}
            </div>
          </section>
        </div>

        <aside class="stack">
          <section class="panel">
            <div class="panel-head">
              <div><h3>班级完成度</h3><p>本周主要课程作业提交情况</p></div>
              <button class="panel-link" type="button" data-route="#/teacher/analytics">分析 ${icon("arrow")}</button>
            </div>
            <div class="panel-body class-bars">
              ${classes
                .map((item) => {
                  const classStudents = state.users.filter(
                    (student) => student.role === "student" && student.classId === item.id,
                  );
                  const expected = Math.max(classStudents.length, 1) * 2;
                  const submitted = submissions.filter(
                    (submission) =>
                      classStudents.some((student) => student.id === submission.studentId) &&
                      ["submitted", "late", "graded", "returned"].includes(submission.status),
                  ).length;
                  const rate = Math.min(100, Math.round((submitted / expected) * 100));
                  return `
                    <div>
                      <div class="class-bar-head"><strong>${esc(item.name)}</strong><span>${rate}%</span></div>
                      <div class="progress"><span style="width:${rate}%"></span></div>
                    </div>
                  `;
                })
                .join("")}
            </div>
          </section>

          <section class="panel">
            <div class="panel-head">
              <div><h3>教学通知</h3><p>平台与课程提醒</p></div>
              <button class="panel-link" type="button" data-route="#/teacher/messages">更多 ${icon("arrow")}</button>
            </div>
            <div class="notice-list">
              ${active
                .slice(0, 3)
                .map(
                  (item) => `
                    <button class="notice-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-action="open-announcement" data-id="${item.id}">
                      <span class="notice-dot"></span>
                      <span class="notice-copy"><strong>${esc(item.title)}</strong><span>${relativeTime(item.startAt)}</span></span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("") || emptyState("暂无有效公告。", "bell")}
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  // Admin dashboard
  function renderAdminHome() {
    const user = currentUser();
    const students = state.users.filter((item) => item.role === "student");
    const teachers = state.users.filter((item) => item.role === "teacher");
    const activeNotice = activeAnnouncements("admin");
    const unread = unreadNotifications(user.id);
    const disabled = state.users.filter((item) => item.status !== "active").length;

    return `
      <section class="home-hero">
        <div class="hero-copy">
          <div class="hero-eyebrow">${esc(formatLongDate(new Date().toISOString()))}<span>平台状态正常</span></div>
          <h1>${greeting()}，${esc(user.name)}</h1>
          <p>当前平台共有 ${state.users.length} 个演示账号、${state.classes.length} 个教学班。课程、作业与资料服务运行正常。</p>
          <div class="hero-actions">
            <button class="btn" type="button" data-route="#/admin/users">${icon("users")} 管理账号</button>
            <button class="btn secondary" type="button" data-route="#/admin/announcements">发布公告</button>
          </div>
        </div>
        <div class="hero-summary">
          <div class="hero-summary-item"><strong>${students.length}</strong><span>演示学生</span></div>
          <div class="hero-summary-item"><strong>${teachers.length}</strong><span>演示教师</span></div>
          <div class="hero-summary-item"><strong>${activeNotice.length}</strong><span>生效公告</span></div>
        </div>
      </section>

      <section class="section-gap metric-grid">
        ${metricCard("users", "账号总数", state.users.length, `${teachers.length} 名教师 · ${students.length} 名学生`, "var(--brand-soft)", "var(--brand-strong)")}
        ${metricCard("grid", "教学班级", state.classes.length, "覆盖 2 个专业方向", "var(--blue-soft)", "var(--blue)")}
        ${metricCard("bell", "待处理提醒", unread.length, disabled ? `${disabled} 个账号被停用` : "暂时没有异常", "var(--warn-soft)", "#b46d18")}
        ${metricCard("chart", "演示数据完整度", "98%", "关联记录均可追踪", "var(--violet-soft)", "var(--violet)")}
      </section>

      <div class="two-col section-gap">
        <section class="panel">
          <div class="panel-head"><div><h3>最近操作记录</h3><p>敏感操作将保留审计信息</p></div></div>
          <div class="activity-list">
            ${state.auditLogs
              .slice(0, 7)
              .map((log) => {
                const operator = userById(log.userId);
                return `
                  <div class="activity-item">
                    <span class="avatar sm">${esc(operator?.name.slice(-1) || "系")}</span>
                    <div class="todo-copy"><strong>${esc(log.action)}</strong><span>${esc(log.detail)}</span></div>
                    <div class="notice-side"><span>${relativeTime(log.createdAt)}</span></div>
                  </div>
                `;
              })
              .join("")}
          </div>
        </section>
        <aside class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>快捷管理</h3><p>常用管理动作</p></div></div>
            <div class="resource-list">
              ${adminQuickLink("users", "用户与权限", "批量导入、角色分配与密码重置", "#/admin/users")}
              ${adminQuickLink("grid", "班级管理", "维护班级与教学归属", "#/admin/classes")}
              ${adminQuickLink("bell", "系统公告", "设置生效时间与下架状态", "#/admin/announcements")}
              ${adminQuickLink("settings", "安全策略", "上传限制与学期设置", "#/admin/settings")}
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>当前生效公告</h3><p>${activeNotice.length} 条</p></div></div>
            <div class="notice-list">
              ${activeNotice
                .slice(0, 3)
                .map(
                  (item) => `
                    <button class="notice-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-action="open-announcement" data-id="${item.id}">
                      <span class="notice-dot"></span>
                      <span class="notice-copy"><strong>${esc(item.title)}</strong><span>${relativeTime(item.startAt)}</span></span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("") || emptyState("暂无生效公告。", "bell")}
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  function metricCard(iconName, label, value, note, soft, color) {
    return `
      <article class="metric-card" style="--metric-soft:${soft};--metric-color:${color}">
        <span class="metric-icon">${icon(iconName)}</span>
        <span>${esc(label)}</span>
        <strong>${esc(value)}</strong>
        <small>${esc(note)}</small>
      </article>
    `;
  }

  function adminQuickLink(iconName, title, subtitle, path) {
    return `
      <button class="resource-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
        data-route="${path}">
        <span class="resource-icon">${icon(iconName)}</span>
        <span class="resource-copy"><strong>${esc(title)}</strong><span>${esc(subtitle)}</span></span>
        ${icon("arrow")}
      </button>
    `;
  }

  function renderCourseCards(courses, role) {
    return `
      <div class="course-grid">
        ${courses
          .map((course) => {
            const courseAssignments = state.assignments.filter(
              (assignment) => assignment.courseId === course.id,
            );
            const resources = state.resources.filter(
              (resource) => resource.courseId === course.id && resource.status === "published",
            );
            let rate = 0;
            let footerText = `${courseAssignments.length} 项作业`;
            if (role === "student") {
              const user = currentUser();
              const completed = courseAssignments.filter((assignment) => {
                const submission = submissionFor(assignment.id, user.id);
                return submission && ["submitted", "late", "graded"].includes(submission.status);
              }).length;
              rate = courseAssignments.length
                ? Math.round((completed / courseAssignments.length) * 100)
                : 0;
              footerText = `完成 ${completed}/${courseAssignments.length}`;
            } else {
              const courseSubmissions = state.submissions.filter((submission) =>
                courseAssignments.some((assignment) => assignment.id === submission.assignmentId),
              );
              rate = Math.min(100, Math.round((courseSubmissions.length / Math.max(courseAssignments.length * 5, 1)) * 100));
              footerText = `${courseSubmissions.length} 份提交`;
            }
            return `
              <button class="course-card" type="button" style="text-align:left;width:100%;--course-tint:${course.tint};--course-color:${course.color}"
                data-route="#/${role}/course/${course.id}">
                <div class="course-top">
                  <span class="course-symbol">${esc(course.shortName)}</span>
                  <span class="course-code">${esc(course.code)} · ${esc(course.property)}</span>
                </div>
                <h3>${esc(course.name)}</h3>
                <p>${esc(course.schedule)} · ${esc(course.room)}</p>
                <div class="course-card-foot">
                  <span>${esc(footerText)}</span>
                  <div class="progress"><span style="width:${rate}%"></span></div>
                </div>
              </button>
            `;
          })
          .join("")}
      </div>
    `;
  }

  function renderCoursesPage() {
    const user = currentUser();
    const courses = user.role === "student" ? studentCourses(user) : teacherCourses(user.id);
    const action =
      user.role === "teacher"
        ? `<div class="cluster">
            <button class="btn secondary" type="button" data-action="open-course-modal">${icon("plus")} 新增课程</button>
            <button class="btn" type="button" data-route="#/teacher/assignment-new">${icon("plus")} 发布作业</button>
          </div>`
        : "";
    return `
      ${pageHead(
        "我的课程",
        user.role === "student"
          ? `${state.settings.term} · 共 ${courses.length} 门课程`
          : `管理本人授课的 ${courses.length} 门课程与对应班级`,
        action,
      )}
      ${courses.length ? renderCourseCards(courses, user.role) : emptyState("当前学期暂无课程。", "book")}
      <section class="section-gap two-col equal">
        <div class="panel">
          <div class="panel-head"><div><h3>${user.role === "student" ? "本学期学习概览" : "教学班分布"}</h3><p>来自课程与班级关联数据</p></div></div>
          <div class="panel-body">
            ${
              user.role === "student"
                ? `
                  <div class="info-list">
                    <div class="info-row"><span>已选学分</span><strong>${courses.reduce((sum, course) => sum + Number(course.credit || 0), 0)} 学分</strong></div>
                    <div class="info-row"><span>完成作业</span><strong>${state.submissions.filter((item) => item.studentId === user.id).length} 次</strong></div>
                    <div class="info-row"><span>学分绩点</span><strong>${state.academic.gpa.toFixed(2)}</strong></div>
                  </div>
                `
                : `
                  <div class="info-list">
                    ${courses
                      .map((course) => `<div class="info-row"><span>${esc(course.name)}</span><strong>${course.classIds.map((id) => classById(id)?.name).filter(Boolean).join("、")}</strong></div>`)
                      .join("")}
                  </div>
                `
            }
          </div>
        </div>
        <div class="panel">
          <div class="panel-head"><div><h3>${user.role === "student" ? "课程属性说明" : "班级教学规模"}</h3><p>${user.role === "student" ? "参考教务系统课程属性显示" : "按教学班统计"}</p></div></div>
          <div class="panel-body">
            ${
              user.role === "student"
                ? `<div class="chip-row">
                    <span class="badge">专业必修</span>
                    <span class="badge blue">通识必修</span>
                    <span class="badge warn">专业选修</span>
                    <span class="badge gray">任选</span>
                  </div>
                  <p class="muted" style="margin-top:12px;font-size:11px;line-height:1.7">课程属性仅用于学业信息展示，本平台不承担正式选课、考试报名或成绩归档职责。</p>`
                : `<div class="info-list">
                    ${state.classes
                      .filter((item) => item.teacherId === user.id)
                      .map((item) => `<div class="info-row"><span>${esc(item.name)}</span><strong>${item.studentCount} 人 · ${esc(item.room)}</strong></div>`)
                      .join("")}
                  </div>`
            }
          </div>
        </div>
      </section>
    `;
  }

  function renderCourseDetail(courseId) {
    const user = currentUser();
    const course = courseById(courseId);
    if (!course) return emptyState("课程不存在或已经下架。", "book");
    if (user.role === "student" && !studentCourses(user).some((item) => item.id === course.id)) {
      return emptyState("你没有访问该课程的权限。", "lock");
    }
    if (user.role === "teacher" && course.teacherId !== user.id) {
      return emptyState("教师只能管理本人授课的课程。", "lock");
    }
    const assignments = state.assignments.filter(
      (assignment) => assignment.courseId === course.id && assignment.status === "published",
    );
    const resources = state.resources.filter(
      (resource) => resource.courseId === course.id && resource.status === "published",
    );
    const questions = state.questions
      .filter((question) => question.courseId === course.id)
      .sort((a, b) => Number(b.pinned) - Number(a.pinned) || new Date(b.createdAt) - new Date(a.createdAt));
    const teacher = userById(course.teacherId);
    const actions =
      user.role === "teacher"
        ? `
          <button class="btn" type="button" data-route="#/teacher/assignment-new?course=${course.id}">${icon("plus")} 发布作业</button>
          <button class="btn secondary" type="button" data-route="#/teacher/resource-new?course=${course.id}">${icon("upload")} 上传资料</button>
          <button class="btn secondary" type="button" data-action="edit-course" data-id="${course.id}">${icon("edit")} 编辑课程</button>
        `
        : `
          <button class="btn" type="button" data-route="#/student/assignments">查看全部作业</button>
          <button class="btn secondary" type="button" data-route="#/student/questions">进入课程答疑</button>
        `;

    return `
      ${breadcrumb([{ label: "我的课程", path: `#/${user.role}/courses` }, { label: course.name }])}
      <section class="course-detail-hero" style="--course-tint:${course.tint};--course-color:${course.color}">
        <div class="course-detail-head">
          <span class="course-symbol">${esc(course.shortName)}</span>
          <div>
            <h1>${esc(course.name)}</h1>
            <p>${esc(course.code)} · ${esc(course.property)} · ${esc(course.credit)} 学分 · ${esc(course.term)}</p>
          </div>
        </div>
        <div class="course-detail-actions">${actions}</div>
        <div class="course-detail-meta">
          <span>${icon("user")} ${esc(teacher?.name || "教师")}</span>
          <span>${icon("clock")} ${esc(course.schedule)}</span>
          <span>${icon("home")} ${esc(course.room)}</span>
          <span>${icon("users")} ${course.classIds.length} 个教学班</span>
        </div>
      </section>

      <div class="detail-grid section-gap">
        <div class="stack">
          <section class="panel">
            <div class="panel-head">
              <div><h3>课程作业</h3><p>${assignments.length} 项已发布作业</p></div>
              <button class="panel-link" type="button" data-route="#/${user.role}/assignments">全部 ${icon("arrow")}</button>
            </div>
            <div class="assignment-stack" style="padding:15px">
              ${
                assignments.length
                  ? assignments
                      .map((assignment) => {
                        const submission =
                          user.role === "student" ? submissionFor(assignment.id, user.id) : null;
                        return `
                          <article class="assignment-card">
                            <div class="assignment-date">
                              <strong>${formatDay(assignment.deadline).day}</strong>
                              <span>${formatDay(assignment.deadline).month}</span>
                            </div>
                            <div class="assignment-copy">
                              <div class="assignment-title-line">
                                <h3>${esc(assignment.title)}</h3>
                                ${user.role === "student" ? assignmentBadge(assignment, user) : '<span class="badge">已发布</span>'}
                              </div>
                              <div class="assignment-meta">
                                <span>${icon("clock")} ${formatDateTime(assignment.deadline)} 截止</span>
                                <span>${icon("file")} ${esc(assignment.submitType === "both" ? "文本或附件" : assignment.submitType === "text" ? "在线文本" : "附件提交")}</span>
                              </div>
                            </div>
                            <div class="assignment-action">
                              <button class="btn sm secondary" type="button" data-route="${
                                user.role === "student"
                                  ? `#/student/assignment/${assignment.id}`
                                  : `#/teacher/submissions?assignment=${assignment.id}`
                              }">${user.role === "student" ? (submission ? "查看" : "去提交") : "查看提交"}</button>
                            </div>
                          </article>
                        `;
                      })
                      .join("")
                  : emptyState("该课程暂时没有作业。", "clipboard")
              }
            </div>
          </section>

          <section class="panel">
            <div class="panel-head">
              <div><h3>课程答疑</h3><p>围绕作业与课程内容的互动讨论</p></div>
              <button class="panel-link" type="button" data-route="#/${user.role}/questions">进入专区 ${icon("arrow")}</button>
            </div>
            <div class="question-list" style="padding:0 15px 15px">
              ${
                questions.length
                  ? questions
                      .slice(0, 2)
                      .map((question) => renderQuestionCard(question, false))
                      .join("")
                  : emptyState("还没有课程提问。", "message")
              }
            </div>
          </section>
        </div>

        <aside class="detail-side">
          <section class="panel">
            <div class="panel-head"><div><h3>课程简介</h3><p>课程目标与学习重点</p></div></div>
            <div class="panel-body">
              <p style="color:var(--ink-soft);font-size:12px;line-height:1.9">${esc(course.intro)}</p>
              <div class="separator" style="margin:16px 0"></div>
              <div class="info-list">
                <div class="info-row"><span>授课教师</span><strong>${esc(teacher?.name || "—")}</strong></div>
                <div class="info-row"><span>课程属性</span><strong>${esc(course.property)}</strong></div>
                <div class="info-row"><span>班级规模</span><strong>${course.classIds.map((id) => classById(id)?.name).filter(Boolean).join("、")}</strong></div>
              </div>
            </div>
          </section>
          <section class="panel">
            <div class="panel-head">
              <div><h3>教学资料</h3><p>${resources.length} 份公开资料</p></div>
              <button class="panel-link" type="button" data-route="#/${user.role}/resources">全部 ${icon("arrow")}</button>
            </div>
            <div class="resource-list">
              ${resources
                .slice(0, 4)
                .map(
                  (resource) => `
                    <button class="resource-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-route="${user.role === "student" ? `#/student/resource/${resource.id}` : `#/teacher/resources?course=${course.id}`}">
                      <span class="resource-icon">${icon("file")}</span>
                      <span class="resource-copy"><strong>${esc(resource.title)}</strong><span>${esc(resource.category)} · ${esc(resource.version)}</span></span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("") || emptyState("暂无教学资料。", "folder")}
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>教学大纲</h3><p>本学期内容安排</p></div></div>
            <div class="panel-body">
              <div style="white-space:pre-wrap;color:var(--ink-soft);font-size:11px;line-height:1.9">${esc(course.syllabus)}</div>
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  function filteredStudentAssignments() {
    const user = currentUser();
    return studentAssignments(user).filter((assignment) => {
      const submission = submissionFor(assignment.id, user.id);
      const filter = uiState.assignmentFilter;
      if (filter === "all") return true;
      if (filter === "pending") {
        return (
          !submission ||
          submission.status === "returned" ||
          (!submission && relativeDeadline(assignment.deadline).expired)
        );
      }
      if (filter === "submitted") return submission && ["submitted", "late"].includes(submission.status);
      if (filter === "graded") return submission?.status === "graded";
      if (filter === "returned") return submission?.status === "returned";
      return true;
    });
  }

  function assignmentCard(assignment, role) {
    const user = currentUser();
    const course = courseById(assignment.courseId);
    const day = formatDay(assignment.deadline);
    const submission = role === "student" ? submissionFor(assignment.id, user.id) : null;
    const deadline = relativeDeadline(assignment.deadline);
    if (role === "student") {
      return `
        <article class="assignment-card">
          <div class="assignment-date"><strong>${day.day}</strong><span>${day.month}</span></div>
          <div class="assignment-copy">
            <div class="assignment-title-line">
              <h3>${esc(assignment.title)}</h3>
              ${assignmentBadge(assignment, user)}
            </div>
            <div class="assignment-meta">
              <span>${icon("book")} ${esc(course?.name || "课程")}</span>
              <span>${icon("clock")} ${formatDateTime(assignment.deadline)} 截止</span>
              <span class="${deadline.tone === "danger" ? "danger-text" : ""}">${esc(deadline.text)}</span>
            </div>
          </div>
          <div class="assignment-action">
            ${submission?.status === "graded" ? `<span class="score-ring" style="--score:${Number(submission.score || 0) * 3.6}deg"><span>${submission.score}</span></span>` : ""}
            <button class="btn sm secondary" type="button" data-route="#/student/assignment/${assignment.id}">
              ${submission ? "查看详情" : "去完成"}
            </button>
          </div>
        </article>
      `;
    }
    const submissions = state.submissions.filter((item) => item.assignmentId === assignment.id);
    const pendingCount = submissions.filter((item) => ["submitted", "late"].includes(item.status)).length;
    return `
      <article class="assignment-card">
        <div class="assignment-date"><strong>${day.day}</strong><span>${day.month}</span></div>
        <div class="assignment-copy">
          <div class="assignment-title-line">
            <h3>${esc(assignment.title)}</h3>
            <span class="badge ${pendingCount ? "warn" : ""}">${pendingCount ? `${pendingCount} 份待批` : "暂无待批"}</span>
          </div>
          <div class="assignment-meta">
            <span>${icon("book")} ${esc(course?.name || "课程")}</span>
            <span>${icon("clock")} ${formatDateTime(assignment.deadline)} 截止</span>
            <span>${icon("users")} 已收到 ${submissions.length} 份</span>
          </div>
        </div>
        <div class="assignment-action">
          <button class="icon-btn" type="button" title="编辑作业" data-route="#/teacher/assignment-edit/${assignment.id}">${icon("edit")}</button>
          <button class="btn sm secondary" type="button" data-route="#/teacher/submissions?assignment=${assignment.id}">查看提交</button>
        </div>
      </article>
    `;
  }

  function renderAssignmentsPage() {
    const user = currentUser();
    if (user.role === "student") {
      const all = studentAssignments(user);
      const filtered = filteredStudentAssignments();
      const pending = all.filter((assignment) => {
        const submission = submissionFor(assignment.id, user.id);
        return !submission || submission.status === "returned";
      }).length;
      const returned = all.filter(
        (assignment) => submissionFor(assignment.id, user.id)?.status === "returned",
      ).length;
      return `
        ${pageHead("作业中心", `共 ${all.length} 项作业，${pending} 项需要处理${returned ? `，其中 ${returned} 项已退回` : ""}`)}
        <div class="toolbar">
          <div class="chip-row">
            ${assignmentFilterChip("all", "全部")}
            ${assignmentFilterChip("pending", "待完成")}
            ${assignmentFilterChip("submitted", "已提交")}
            ${assignmentFilterChip("graded", "已批阅")}
            ${assignmentFilterChip("returned", "退回重交")}
          </div>
          <span class="muted" style="font-size:11px">当前显示 ${filtered.length} 项</span>
        </div>
        <div class="assignment-stack">
          ${filtered.map((assignment) => assignmentCard(assignment, "student")).join("") || emptyState("该筛选条件下没有作业。", "clipboard")}
        </div>
      `;
    }

    const courses = teacherCourses(user.id);
    const courseIds = new Set(courses.map((course) => course.id));
    const assignments = state.assignments
      .filter((assignment) => courseIds.has(assignment.courseId))
      .sort((a, b) => new Date(b.createdAt) - new Date(a.createdAt));
    return `
      ${pageHead(
        "作业管理",
        `管理本人课程的 ${assignments.length} 项作业，跟踪提交与批阅进度`,
        `<button class="btn" type="button" data-route="#/teacher/assignment-new">${icon("plus")} 发布作业</button>`,
      )}
      <div class="assignment-stack">
        ${assignments.map((assignment) => assignmentCard(assignment, "teacher")).join("") || emptyState("还没有发布作业。", "clipboard")}
      </div>
    `;
  }

  function assignmentFilterChip(value, label) {
    return `<button class="chip ${uiState.assignmentFilter === value ? "active" : ""}" type="button"
      data-action="filter-assignments" data-filter="${value}">${esc(label)}</button>`;
  }

  function renderStudentAssignmentDetail(assignmentId) {
    const user = currentUser();
    const assignment = assignmentById(assignmentId);
    if (!assignment) return emptyState("作业不存在或已经被删除。", "clipboard");
    const course = courseById(assignment.courseId);
    if (!studentCourses(user).some((item) => item.id === course?.id)) {
      return emptyState("你没有访问该作业的权限。", "lock");
    }
    const submission = submissionFor(assignment.id, user.id);
    const deadline = relativeDeadline(assignment.deadline);
    const canSubmit =
      !submission ||
      submission.status === "returned" ||
      uiState.resubmitAssignmentId === assignment.id;
    const statusBanner = submission
      ? submission.status === "graded"
        ? `<div class="status-banner"><span>${icon("check")}</span><div><strong>作业已批阅，得分 ${submission.score} 分。</strong><br />批阅时间：${formatDateTime(submission.gradedAt)}</div></div>`
        : submission.status === "returned"
          ? `<div class="status-banner danger"><span>${icon("info")}</span><div><strong>教师已退回作业，请根据反馈修改后重新提交。</strong><br />${esc(submission.feedback)}</div></div>`
          : `<div class="status-banner blue"><span>${icon("check")}</span><div><strong>作业已提交，等待教师批阅。</strong><br />提交时间：${formatDateTime(submission.submittedAt)}</div></div>`
      : deadline.expired
        ? `<div class="status-banner warn"><span>${icon("clock")}</span><div><strong>作业已超过截止时间。</strong><br />原型允许继续提交，但会记录为“迟交”状态。</div></div>`
        : `<div class="status-banner warn"><span>${icon("clock")}</span><div><strong>尚未提交。</strong><br />${esc(deadline.text)}，请在截止时间前完成。</div></div>`;

    return `
      ${breadcrumb([{ label: "作业中心", path: "#/student/assignments" }, { label: assignment.title }])}
      ${pageHead(
        assignment.title,
        `${course?.name || "课程"} · ${deadline.text}`,
        submission?.status === "submitted" && new Date(assignment.deadline) > new Date()
          ? `<button class="btn secondary" type="button" data-action="show-resubmit" data-id="${assignment.id}">${icon("refresh")} 重新提交</button>`
          : "",
      )}
      <div class="detail-grid">
        <div class="stack">
          <section class="panel detail-main">
            <div class="detail-title">
              <div>
                <h2>作业要求</h2>
                <p>发布时间 ${formatDateTime(assignment.createdAt)}</p>
              </div>
              ${assignmentBadge(assignment, user)}
            </div>
            <div class="status-banner ${deadline.expired && !submission ? "warn" : ""}" style="margin-top:18px">${statusBanner.replace(/^<div class="status-banner[^"]*">|<\/div>$/g, "")}</div>
            <div class="prose-block">${esc(assignment.content)}</div>
            ${
              assignment.attachment
                ? `<div class="attachment-box">
                    <span class="resource-icon">${icon("file")}</span>
                    <div><strong>${esc(assignment.attachment)}</strong><span>教师附件 · ${esc(assignment.attachmentSize || "未知大小")}</span></div>
                    <button class="icon-btn" type="button" data-action="download-attachment" data-id="${assignment.id}" title="下载附件">${icon("download")}</button>
                  </div>`
                : ""
            }
          </section>

          ${
            submission && submission.status !== "returned"
              ? `
                <section class="panel detail-main">
                  <div class="panel-head" style="padding:0 0 16px"><div><h3>我的提交</h3><p>当前状态：${STATUS_LABELS[submission.status]}</p></div>${statusBadge(submission.status)}</div>
                  <div class="submission-preview">
                    <div class="submission-meta">
                      <div class="mini-metric"><span>提交时间</span><strong>${formatDateTime(submission.submittedAt)}</strong></div>
                      <div class="mini-metric"><span>提交形式</span><strong>${submission.fileName ? "附件" : "在线文本"}</strong></div>
                      <div class="mini-metric"><span>${submission.status === "graded" ? "作业得分" : "批阅状态"}</span><strong>${submission.status === "graded" ? `${submission.score} 分` : "等待批阅"}</strong></div>
                    </div>
                    ${submission.text ? `<div class="prose-block" style="padding:0">${esc(submission.text)}</div>` : ""}
                    ${submission.fileName ? `<div class="attachment-box"><span class="resource-icon">${icon("file")}</span><div><strong>${esc(submission.fileName)}</strong><span>${esc(submission.fileSize || "")}</span></div></div>` : ""}
                    ${submission.status === "graded" ? `<div class="teacher-feedback"><strong>${icon("message")} 教师评语</strong><p>${esc(submission.feedback || "教师未填写文字评语。")}</p></div>` : ""}
                  </div>
                </section>
              `
              : ""
          }

          ${
            canSubmit
              ? renderSubmissionForm(assignment, submission)
              : ""
          }
        </div>

        <aside class="detail-side">
          <section class="panel">
            <div class="panel-head"><div><h3>提交信息</h3><p>作业规则与时间</p></div></div>
            <div class="panel-body">
              <div class="info-list">
                <div class="info-row"><span>所属课程</span><strong>${esc(course?.name || "—")}</strong></div>
                <div class="info-row"><span>截止时间</span><strong>${formatDateTime(assignment.deadline)}</strong></div>
                <div class="info-row"><span>提交形式</span><strong>${assignment.submitType === "both" ? "文本或附件" : assignment.submitType === "text" ? "在线文本" : "附件文件"}</strong></div>
                <div class="info-row"><span>满分</span><strong>${assignment.maxScore} 分</strong></div>
                <div class="info-row"><span>当前状态</span><strong>${submission ? STATUS_LABELS[submission.status] : deadline.expired ? "已截止" : "待提交"}</strong></div>
              </div>
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>遇到问题？</h3><p>向授课教师发起提问</p></div></div>
            <div class="panel-body">
              <p class="muted" style="font-size:11px;line-height:1.75">提问会自动关联当前课程和作业，教师回复后可在消息中心查看。</p>
              <button class="btn secondary full" style="margin-top:14px" type="button" data-action="ask-question" data-course="${course?.id}" data-assignment="${assignment.id}">${icon("message")} 发起提问</button>
            </div>
          </section>
          <section class="status-banner">
            ${icon("lock")}
            <div>你的提交和成绩仅本人与授课教师可见，其他学生无法查看。</div>
          </section>
        </aside>
      </div>
    `;
  }

  function renderSubmissionForm(assignment, submission) {
    return `
      <section class="panel detail-main" id="submission-form-section">
        <div class="panel-head" style="padding:0 0 16px">
          <div><h3>${submission?.status === "returned" ? "重新提交作业" : "提交作业"}</h3><p>文件大小不超过 ${state.settings.maxUploadMB}MB</p></div>
          <span class="badge ${relativeDeadline(assignment.deadline).tone === "danger" ? "danger" : "blue"}">${esc(relativeDeadline(assignment.deadline).text)}</span>
        </div>
        <form class="form-grid" data-form="submission" data-assignment-id="${assignment.id}">
          ${
            assignment.submitType !== "file"
              ? `<label class="field span-2">
                  <span class="field-label">在线文本内容 ${assignment.submitType === "both" ? "（可选）" : ""}</span>
                  <textarea class="textarea" name="text" placeholder="填写你的作答、说明或提交备注..." ${assignment.submitType === "text" ? "required" : ""}>${esc(submission?.status === "returned" ? submission.text : "")}</textarea>
                </label>`
              : ""
          }
          ${
            assignment.submitType !== "text"
              ? `<label class="field span-2">
                  <span class="field-label">附件文件 ${assignment.submitType === "both" ? "（可选）" : ""}</span>
                  <span class="file-drop" data-file-drop>
                    <input type="file" name="attachment" accept=".pdf,.doc,.docx,.ppt,.pptx,.xls,.xlsx,.zip,.txt,.md,.jpg,.jpeg,.png" ${assignment.submitType === "file" ? "required" : ""} />
                    ${icon("upload")}
                    <strong>点击选择文件</strong>
                    <span>支持 PDF、Word、PPT、ZIP、TXT、图片，最大 ${state.settings.maxUploadMB}MB</span>
                  </span>
                </label>`
              : ""
          }
          <div class="span-2">
            <div class="status-banner ${relativeDeadline(assignment.deadline).expired ? "warn" : ""}">
              ${icon(relativeDeadline(assignment.deadline).expired ? "clock" : "info")}
              <div>${relativeDeadline(assignment.deadline).expired ? "当前已超过截止时间，提交后将自动记录为迟交。" : "提交后作业进入待批阅状态；如教师退回，可依据反馈重新提交。"}</div>
            </div>
            <div class="form-actions">
              <button class="btn" type="submit">${icon("upload")} 确认提交</button>
            </div>
          </div>
        </form>
      </section>
    `;
  }

  function renderAssignmentForm(assignmentId = null) {
    const user = currentUser();
    const courses = teacherCourses(user.id);
    const assignment = assignmentId ? assignmentById(assignmentId) : null;
    if (assignmentId && !assignment) return emptyState("作业不存在。", "clipboard");
    if (assignment && !courses.some((course) => course.id === assignment.courseId)) {
      return emptyState("教师只能编辑本人课程的作业。", "lock");
    }
    const params = routeContext().params;
    const selectedCourse =
      assignment?.courseId ||
      (params.get("course") && courses.some((course) => course.id === params.get("course"))
        ? params.get("course")
        : courses[0]?.id);
    const submitType = assignment?.submitType || "both";
    return `
      ${breadcrumb([{ label: "作业管理", path: "#/teacher/assignments" }, { label: assignment ? "编辑作业" : "发布作业" }])}
      ${pageHead(
        assignment ? "编辑作业" : "发布新作业",
        "设置清晰的要求和截止时间，发布后学生将收到消息提醒",
      )}
      <form class="form-card" data-form="assignment" data-id="${assignment?.id || ""}">
        <section class="form-section">
          <div class="form-section-title"><span>01</span>基础信息</div>
          <div class="form-grid">
            <label class="field">
              <span>所属课程</span>
              <select class="select" name="courseId" required>
                ${courses.map((course) => `<option value="${course.id}" ${selectedCourse === course.id ? "selected" : ""}>${esc(course.name)}</option>`).join("")}
              </select>
            </label>
            <label class="field">
              <span>作业满分</span>
              <input class="input" name="maxScore" type="number" min="1" max="150" value="${assignment?.maxScore || 100}" required />
            </label>
            <label class="field span-2">
              <span>作业标题</span>
              <input class="input" name="title" maxlength="60" placeholder="例如：需求分析建模" value="${esc(assignment?.title || "")}" required />
            </label>
            <label class="field span-2">
              <span>截止时间</span>
              <input class="input" name="deadline" type="datetime-local" value="${esc(assignment?.deadline || "")}" required />
            </label>
          </div>
        </section>

        <section class="form-section">
          <div class="form-section-title"><span>02</span>作业要求</div>
          <label class="field">
            <span>内容与评分说明</span>
            <textarea class="textarea" name="content" style="min-height:190px" placeholder="建议写清提交内容、格式、数量要求和评分关注点..." required>${esc(assignment?.content || "")}</textarea>
          </label>
        </section>

        <section class="form-section">
          <div class="form-section-title"><span>03</span>提交设置</div>
          <div class="field">
            <span class="field-label">学生提交形式</span>
            <div class="radio-group">
              <label class="radio-card"><input type="radio" name="submitType" value="text" ${submitType === "text" ? "checked" : ""} /><span><strong>在线文本</strong><span>适合简答与短篇内容</span></span></label>
              <label class="radio-card"><input type="radio" name="submitType" value="file" ${submitType === "file" ? "checked" : ""} /><span><strong>附件文件</strong><span>适合报告、课件与压缩包</span></span></label>
              <label class="radio-card"><input type="radio" name="submitType" value="both" ${submitType === "both" ? "checked" : ""} /><span><strong>文本或附件</strong><span>两种形式均可提交</span></span></label>
            </div>
          </div>
          <label class="field" style="margin-top:16px">
            <span>作业附件（可选）</span>
            <span class="file-drop" data-file-drop>
              <input type="file" name="attachment" accept=".pdf,.doc,.docx,.ppt,.pptx,.xls,.xlsx,.zip,.txt,.md,.jpg,.jpeg,.png" />
              ${icon("file")}
              <strong>${esc(assignment?.attachment || "点击上传作业模板或参考资料")}</strong>
              <span>教师附件将随作业一起展示</span>
            </span>
          </label>
        </section>

        <div class="status-banner">
          ${icon("bell")}
          <div>发布后，作业将立即出现在所选课程学生的待办清单中，并生成站内消息提醒。</div>
        </div>
        <div class="form-actions">
          <button class="btn secondary" type="button" data-route="#/teacher/assignments">取消</button>
          <button class="btn" type="submit">${icon(assignment ? "check" : "plus")} ${assignment ? "保存修改" : "发布作业"}</button>
        </div>
      </form>
    `;
  }

  function teacherSubmissionData(assignmentId = "") {
    const user = currentUser();
    const courses = teacherCourses(user.id);
    const courseIds = new Set(courses.map((course) => course.id));
    const assignments = state.assignments.filter((assignment) => courseIds.has(assignment.courseId));
    const selectedId =
      assignmentId ||
      uiState.submissionAssignmentId ||
      assignments.find((assignment) =>
        state.submissions.some(
          (submission) =>
            submission.assignmentId === assignment.id &&
            ["submitted", "late"].includes(submission.status),
        ),
      )?.id ||
      assignments[0]?.id ||
      "";
    const selectedAssignment = assignmentById(selectedId);
    const submissions = state.submissions
      .filter((submission) => submission.assignmentId === selectedId)
      .sort((a, b) => new Date(b.submittedAt) - new Date(a.submittedAt));
    return { assignments, selectedId, selectedAssignment, submissions };
  }

  function renderSubmissionsPage(params = new URLSearchParams()) {
    const user = currentUser();
    const { assignments, selectedId, selectedAssignment, submissions } = teacherSubmissionData(
      params.get("assignment") || "",
    );
    uiState.submissionAssignmentId = selectedId;
    const gradedCount = submissions.filter((submission) => submission.status === "graded").length;
    const pendingCount = submissions.filter((submission) =>
      ["submitted", "late"].includes(submission.status),
    ).length;
    const average =
      gradedCount > 0
        ? Math.round(
            submissions
              .filter((submission) => submission.status === "graded")
              .reduce((sum, submission) => sum + Number(submission.score || 0), 0) / gradedCount,
          )
        : 0;
    return `
      ${pageHead(
        "提交与批阅",
        "查看班级提交进度、在线评分、填写评语或退回重交",
        `<button class="btn secondary" type="button" data-action="export-submissions" data-assignment="${selectedId}">${icon("download")} 导出成绩</button>`,
      )}
      <div class="toolbar">
        <div class="search-box" style="min-width:280px">
          ${icon("clipboard")}
          <select class="select" data-change-action="filter-submissions" aria-label="选择作业">
            ${assignments.map((assignment) => {
              const course = courseById(assignment.courseId);
              return `<option value="${assignment.id}" ${assignment.id === selectedId ? "selected" : ""}>${esc(course?.name || "")} · ${esc(assignment.title)}</option>`;
            }).join("")}
          </select>
        </div>
        <div class="chip-row">
          <span class="badge warn">${pendingCount} 份待批</span>
          <span class="badge">${gradedCount} 份已批</span>
          <span class="badge gray">平均 ${average} 分</span>
        </div>
      </div>

      ${
        selectedAssignment
          ? `
            <section class="panel" style="margin-bottom:16px">
              <div class="panel-body" style="display:flex;align-items:center;justify-content:space-between;gap:16px;flex-wrap:wrap">
                <div>
                  <div class="assignment-title-line"><h3>${esc(selectedAssignment.title)}</h3><span class="badge">${submissions.length} 份提交</span></div>
                  <p class="muted" style="font-size:10px;margin-top:4px">截止时间 ${formatDateTime(selectedAssignment.deadline)} · 满分 ${selectedAssignment.maxScore} 分</p>
                </div>
                <div class="progress" style="max-width:260px;flex:1;min-width:150px"><span style="width:${submissions.length ? Math.min(100, (gradedCount / submissions.length) * 100) : 0}%"></span></div>
              </div>
            </section>
            ${
              submissions.length
                ? `
                  <div class="table-wrap">
                    <table class="data-table">
                      <thead><tr><th>学生</th><th>提交时间</th><th>状态</th><th>分数</th><th>反馈</th><th>操作</th></tr></thead>
                      <tbody>
                        ${submissions
                          .map((submission) => {
                            const student = userById(submission.studentId);
                            return `
                              <tr>
                                <td><div class="table-person"><span class="avatar sm ${submission.status === "late" ? "orange" : ""}">${esc(student?.name.slice(-1) || "?")}</span><span><strong>${esc(student?.name || "未知学生")}</strong><span>${esc(student?.id || "")}</span></span></div></td>
                                <td>${formatDateTime(submission.submittedAt)}</td>
                                <td>${statusBadge(submission.status)}</td>
                                <td><strong>${submission.status === "graded" && submission.score !== null ? `${submission.score} 分` : "—"}</strong></td>
                                <td><span style="display:block;max-width:210px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(submission.feedback || "未填写")}</span></td>
                                <td><div class="table-actions"><button class="btn sm ${["submitted", "late"].includes(submission.status) ? "" : "secondary"}" type="button" data-route="#/teacher/grade/${submission.id}">${["submitted", "late"].includes(submission.status) ? "批阅" : "查看"}</button></div></td>
                              </tr>
                            `;
                          })
                          .join("")}
                      </tbody>
                    </table>
                  </div>
                  <p class="mobile-scroll-hint">表格支持左右滑动查看完整字段</p>
                `
                : emptyState("该作业暂无学生提交。", "clipboard")
            }
          `
          : emptyState("还没有可批阅的作业，请先发布作业。", "clipboard")
      }
    `;
  }

  function renderGradePage(submissionId) {
    const user = currentUser();
    const submission = submissionById(submissionId);
    if (!submission) return emptyState("提交记录不存在。", "clipboard");
    const assignment = assignmentById(submission.assignmentId);
    const course = courseById(assignment?.courseId);
    if (!assignment || course?.teacherId !== user.id) {
      return emptyState("教师只能批阅本人课程的提交。", "lock");
    }
    const student = userById(submission.studentId);
    const graded = ["graded", "returned"].includes(submission.status);
    return `
      ${breadcrumb([{ label: "提交与批阅", path: `#/teacher/submissions?assignment=${assignment.id}` }, { label: student?.name || "学生提交" }])}
      ${pageHead(
        "作业批阅",
        `${assignment.title} · ${student?.name || "学生"}`,
        `<button class="btn secondary" type="button" data-route="#/teacher/submissions?assignment=${assignment.id}">${icon("back")} 返回列表</button>`,
      )}
      <div class="detail-grid">
        <div class="stack">
          <section class="panel detail-main">
            <div class="detail-title">
              <div><h2>${esc(student?.name || "学生")}的提交</h2><p>${esc(student?.id || "")} · ${formatDateTime(submission.submittedAt)}</p></div>
              ${statusBadge(submission.status)}
            </div>
            <div class="submission-meta" style="margin-top:18px">
              <div class="mini-metric"><span>提交状态</span><strong>${STATUS_LABELS[submission.status]}</strong></div>
              <div class="mini-metric"><span>课程</span><strong>${esc(course?.name || "—")}</strong></div>
              <div class="mini-metric"><span>提交形式</span><strong>${submission.fileName ? "附件文件" : "在线文本"}</strong></div>
            </div>
            ${
              submission.text
                ? `<h3 style="margin-top:24px;font-size:14px">在线文本</h3><div class="prose-block">${esc(submission.text)}</div>`
                : ""
            }
            ${
              submission.fileName
                ? `<div class="attachment-box" style="margin-top:${submission.text ? "12px" : "20px"}">
                    <span class="resource-icon">${icon("file")}</span>
                    <div><strong>${esc(submission.fileName)}</strong><span>${esc(submission.fileSize || "")}</span></div>
                    <button class="icon-btn" type="button" data-action="download-submission" data-id="${submission.id}" title="下载演示附件">${icon("download")}</button>
                  </div>`
                : ""
            }
          </section>
          ${
            graded && submission.feedback
              ? `<section class="teacher-feedback"><strong>${icon("message")} 已填写反馈</strong><p>${esc(submission.feedback)}</p></section>`
              : ""
          }
        </div>
        <aside class="detail-side">
          <section class="panel">
            <div class="panel-head"><div><h3>评分与反馈</h3><p>保存后将通知学生</p></div></div>
            <div class="panel-body">
              <form data-form="grade" data-id="${submission.id}">
                <div class="field">
                  <label for="grade-score">作业分数（满分 ${assignment.maxScore}）</label>
                  <input class="input" id="grade-score" name="score" type="number" min="0" max="${assignment.maxScore}" step="0.5" value="${submission.score ?? ""}" placeholder="请输入分数" required />
                </div>
                <div class="field" style="margin-top:14px">
                  <label for="grade-status">批阅结果</label>
                  <select class="select" id="grade-status" name="status">
                    <option value="graded" ${submission.status === "graded" ? "selected" : ""}>通过并完成批阅</option>
                    <option value="returned" ${submission.status === "returned" ? "selected" : ""}>退回重交</option>
                  </select>
                </div>
                <div class="field" style="margin-top:14px">
                  <label for="grade-feedback">教师评语</label>
                  <textarea class="textarea" id="grade-feedback" name="feedback" style="min-height:150px" placeholder="说明优点、问题和修改建议..." required>${esc(submission.feedback || "")}</textarea>
                </div>
                <div class="status-banner blue" style="margin-top:14px">
                  ${icon("info")}
                  <div>退回重交时，请明确给出修改要求；系统会生成站内通知并允许学生再次提交。</div>
                </div>
                <button class="btn full" type="submit" style="margin-top:16px">${icon("check")} 保存批阅结果</button>
              </form>
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>学生信息</h3><p>仅用于本次教学批阅</p></div></div>
            <div class="panel-body">
              <div class="info-list">
                <div class="info-row"><span>姓名</span><strong>${esc(student?.name || "—")}</strong></div>
                <div class="info-row"><span>学号</span><strong>${esc(student?.id || "—")}</strong></div>
                <div class="info-row"><span>班级</span><strong>${esc(student?.className || "—")}</strong></div>
                <div class="info-row"><span>提交时间</span><strong>${formatDateTime(submission.submittedAt)}</strong></div>
              </div>
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  function renderResourceCards(resources, role) {
    return `
      <div class="resource-library">
        ${resources
          .map((resource) => {
            const course = courseById(resource.courseId);
            return `
              <article class="resource-card" style="--resource-color:${course?.color || "#0f9f89"};--resource-tint:${course?.tint || "#e8f7f3"}">
                <div class="resource-card-icon">${icon("file")}</div>
                <div class="resource-card-copy">
                  <div class="cluster" style="gap:6px">
                    <span class="badge" style="background:${course?.tint || "var(--brand-soft)"};color:${course?.color || "var(--brand-strong)"}">${esc(resource.category)}</span>
                    <span class="badge gray">${esc(resource.version)}</span>
                  </div>
                  <h3>${esc(resource.title)}</h3>
                  <p>${esc(course?.name || "课程")} · ${esc(resource.fileSize)} · 更新于 ${formatDateTime(resource.uploadedAt)}</p>
                </div>
                <div class="resource-card-actions">
                  ${
                    role === "student"
                      ? `<button class="btn sm secondary" type="button" data-route="#/student/resource/${resource.id}">${icon("eye")} 阅读</button>`
                      : `
                        <button class="icon-btn" type="button" title="更新版本" data-action="new-resource-version" data-id="${resource.id}">${icon("refresh")}</button>
                        <button class="btn sm ${resource.status === "published" ? "secondary" : ""}" type="button" data-action="toggle-resource" data-id="${resource.id}">${resource.status === "published" ? "下架" : "重新上架"}</button>
                      `
                  }
                </div>
              </article>
            `;
          })
          .join("")}
      </div>
    `;
  }

  function renderResourcesPage() {
    const user = currentUser();
    if (user.role === "student") {
      const courses = studentCourses(user);
      const courseIds = new Set(courses.map((course) => course.id));
      const resources = state.resources
        .filter(
          (resource) =>
            courseIds.has(resource.courseId) &&
            resource.status === "published" &&
            resource.visibleClassIds.includes(user.classId),
        )
        .sort((a, b) => new Date(b.uploadedAt) - new Date(a.uploadedAt));
      return `
        ${pageHead("教学资料", `共 ${resources.length} 份公开资料，按课程和分类整理`)}
        <div class="chip-row" style="margin-bottom:16px">
          <button class="chip ${uiState.resourceCourseFilter === "all" ? "active" : ""}" type="button" data-action="filter-resources" data-filter="all">全部课程</button>
          ${courses.map((course) => `<button class="chip ${uiState.resourceCourseFilter === course.id ? "active" : ""}" type="button" data-action="filter-resources" data-filter="${course.id}">${esc(course.name)}</button>`).join("")}
        </div>
        ${renderResourceCards(resources.filter((resource) => uiState.resourceCourseFilter === "all" || resource.courseId === uiState.resourceCourseFilter), "student")}
      `;
    }

    const courses = teacherCourses(user.id);
    const courseIds = new Set(courses.map((course) => course.id));
    const resources = state.resources
      .filter((resource) => courseIds.has(resource.courseId))
      .sort((a, b) => new Date(b.uploadedAt) - new Date(a.uploadedAt));
    const published = resources.filter((resource) => resource.status === "published").length;
    return `
      ${pageHead(
        "教学资源",
        `管理 ${resources.length} 份资料，其中 ${published} 份公开可见`,
        `<button class="btn" type="button" data-route="#/teacher/resource-new">${icon("upload")} 上传资料</button>`,
      )}
      ${resources.length ? renderResourceCards(resources, "teacher") : emptyState("还没有上传教学资料。", "folder")}
    `;
  }

  function renderResourceForm() {
    const user = currentUser();
    const courses = teacherCourses(user.id);
    const params = routeContext().params;
    const selectedCourse = courses.some((course) => course.id === params.get("course"))
      ? params.get("course")
      : courses[0]?.id;
    return `
      ${breadcrumb([{ label: "教学资源", path: "#/teacher/resources" }, { label: "上传资料" }])}
      ${pageHead("发布教学资料", "按课程与分类整理资料，并设置班级可见范围")}
      <form class="form-card" data-form="resource">
        <section class="form-section">
          <div class="form-section-title"><span>01</span>资料信息</div>
          <div class="form-grid">
            <label class="field">
              <span>所属课程</span>
              <select class="select" name="courseId" required>
                ${courses.map((course) => `<option value="${course.id}" ${selectedCourse === course.id ? "selected" : ""}>${esc(course.name)}</option>`).join("")}
              </select>
            </label>
            <label class="field">
              <span>资料分类</span>
              <select class="select" name="category">${RESOURCE_CATEGORIES.map((category) => `<option>${category}</option>`).join("")}</select>
            </label>
            <label class="field span-2">
              <span>资料标题</span>
              <input class="input" name="title" maxlength="60" placeholder="例如：需求规格说明书写作规范" required />
            </label>
            <label class="field span-2">
              <span>资料简介</span>
              <textarea class="textarea" name="summary" style="min-height:90px" placeholder="简要说明资料内容和适用场景..." required></textarea>
            </label>
          </div>
        </section>
        <section class="form-section">
          <div class="form-section-title"><span>02</span>文件与版本</div>
          <div class="form-grid">
            <label class="field">
              <span>版本号</span>
              <input class="input" name="version" value="v1.0" pattern="v[0-9]+\.[0-9]+" required />
            </label>
            <label class="field">
              <span>可见班级</span>
              <select class="select" name="visibility">
                ${user.role === "teacher" && courses.length ? `<option value="course">所选课程的全部班级</option>` : ""}
                ${state.classes
                  .filter((item) => item.teacherId === user.id)
                  .map((item) => `<option value="${item.id}">${esc(item.name)}</option>`)
                  .join("")}
              </select>
            </label>
            <label class="field span-2">
              <span>资料文件</span>
              <span class="file-drop" data-file-drop>
                <input type="file" name="attachment" accept=".pdf,.doc,.docx,.ppt,.pptx,.xls,.xlsx,.zip,.txt,.md,.jpg,.jpeg,.png" required />
                ${icon("upload")}
                <strong>点击选择教学资料</strong>
                <span>最大 ${state.settings.maxUploadMB}MB；原型仅保存文件元数据，不保存原始二进制内容</span>
              </span>
            </label>
          </div>
        </section>
        <div class="status-banner">
          ${icon("lock")}
          <div>资料仅对所选班级学生可见。平台会记录版本号和更新时间，后续可下架或在版本更新时保留历史信息。</div>
        </div>
        <div class="form-actions">
          <button class="btn secondary" type="button" data-route="#/teacher/resources">取消</button>
          <button class="btn" type="submit">${icon("upload")} 发布资料</button>
        </div>
      </form>
    `;
  }

  function renderResourceReader(resourceId) {
    const user = currentUser();
    const resource = resourceById(resourceId);
    if (!resource) return emptyState("资料不存在或已经下架。", "folder");
    const course = courseById(resource.courseId);
    if (
      !resource.visibleClassIds.includes(user.classId) ||
      resource.status !== "published" ||
      !studentCourses(user).some((item) => item.id === resource.courseId)
    ) {
      return emptyState("你没有阅读该资料的权限。", "lock");
    }
    return `
      ${breadcrumb([{ label: "教学资料", path: "#/student/resources" }, { label: resource.title }])}
      <div class="reader-layout">
        <article class="reader-sheet">
          <div class="reader-kicker">${esc(course?.name || "课程")} · ${esc(resource.category)}</div>
          <h1>${esc(resource.title)}</h1>
          <div class="reader-meta">
            <span>${esc(resource.fileName)}</span>
            <span>${esc(resource.version)}</span>
            <span>${esc(resource.fileSize)}</span>
            <span>更新于 ${formatDateTime(resource.uploadedAt)}</span>
          </div>
          <p style="margin-top:26px;padding-bottom:20px;border-bottom:1px solid var(--line);font-size:14px;color:var(--muted)">${esc(resource.summary)}</p>
          ${(resource.chapters || [])
            .map(
              (chapter, index) => `
                <section id="chapter-${index + 1}">
                  <h2>${esc(chapter.title)}</h2>
                  ${(chapter.paragraphs || []).map((paragraph) => `<p>${esc(paragraph)}</p>`).join("")}
                  ${(chapter.bullets || []).length ? `<ul>${chapter.bullets.map((bullet) => `<li>${esc(bullet)}</li>`).join("")}</ul>` : ""}
                  ${
                    chapter.table
                      ? `<table class="reader-table"><thead><tr>${chapter.table.headers.map((header) => `<th>${esc(header)}</th>`).join("")}</tr></thead><tbody>${chapter.table.rows.map((row) => `<tr>${row.map((cell) => `<td>${esc(cell)}</td>`).join("")}</tr>`).join("")}</tbody></table>`
                      : ""
                  }
                </section>
              `,
            )
            .join("")}
        </article>
        <aside class="detail-side reader-toc-wrap">
          <section class="panel">
            <div class="panel-head"><div><h3>资料目录</h3><p>${(resource.chapters || []).length} 个章节</p></div></div>
            <div class="panel-body reader-toc">
              ${(resource.chapters || [])
                .map((chapter, index) => `<button type="button" data-action="reader-jump" data-target="chapter-${index + 1}">${String(index + 1).padStart(2, "0")} · ${esc(chapter.title)}</button>`)
                .join("")}
            </div>
          </section>
          <section class="panel">
            <div class="panel-body">
              <button class="btn full" type="button" data-action="download-resource" data-id="${resource.id}">${icon("download")} 下载资料摘要</button>
              <p class="muted" style="font-size:9px;line-height:1.6;margin-top:9px;text-align:center">演示环境下载可读文本摘要，不包含原始文件二进制内容。</p>
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  function lineChart(points, labels) {
    const width = 420;
    const height = 180;
    const left = 24;
    const right = 16;
    const top = 18;
    const bottom = 33;
    const values = points.length ? points : [0];
    const max = Math.max(...values, 100);
    const min = Math.min(...values, 0);
    const span = Math.max(max - min, 1);
    const xStep = values.length > 1 ? (width - left - right) / (values.length - 1) : 0;
    const coords = values.map((value, index) => {
      const x = values.length > 1 ? left + index * xStep : width / 2;
      const y = top + ((max - value) / span) * (height - top - bottom);
      return [x, y];
    });
    const line = coords.map(([x, y], index) => `${index ? "L" : "M"}${x.toFixed(1)} ${y.toFixed(1)}`).join(" ");
    const area = `${line} L${coords.at(-1)[0].toFixed(1)} ${height - bottom} L${coords[0][0].toFixed(1)} ${height - bottom} Z`;
    return `
      <svg class="chart-svg" viewBox="0 0 ${width} ${height}" role="img" aria-label="成绩趋势图">
        <defs>
          <linearGradient id="chart-area" x1="0" y1="0" x2="0" y2="1">
            <stop offset="0%" stop-color="#0f9f89" stop-opacity=".22"/>
            <stop offset="100%" stop-color="#0f9f89" stop-opacity="0"/>
          </linearGradient>
        </defs>
        ${[0, 1, 2, 3].map((row) => {
          const y = top + (row * (height - top - bottom)) / 3;
          return `<line x1="${left}" y1="${y}" x2="${width - right}" y2="${y}" stroke="#edf2f0" stroke-width="1"/>`;
        }).join("")}
        <path d="${area}" fill="url(#chart-area)"/>
        <path d="${line}" fill="none" stroke="#0f9f89" stroke-width="2.5" stroke-linecap="round" stroke-linejoin="round"/>
        ${coords.map(([x, y], index) => `
          <circle cx="${x}" cy="${y}" r="4.5" fill="white" stroke="#0f9f89" stroke-width="2"/>
          <text x="${x}" y="${y - 10}" text-anchor="middle" class="chart-label" style="font-weight:700;fill:#17231f">${values[index]}</text>
          <text x="${x}" y="${height - 12}" text-anchor="middle" class="chart-label">${esc(labels[index] || "").slice(0, 7)}</text>
        `).join("")}
      </svg>
    `;
  }

  function renderGradesPage() {
    const user = currentUser();
    const courses = studentCourses(user);
    const graded = state.submissions
      .filter((submission) => submission.studentId === user.id && submission.score !== null)
      .sort(
        (a, b) =>
          new Date(assignmentById(a.assignmentId)?.deadline || 0) -
          new Date(assignmentById(b.assignmentId)?.deadline || 0),
      );
    const chartValues = graded.map((submission) => Number(submission.score));
    const chartLabels = graded.map((submission) => assignmentById(submission.assignmentId)?.title || "作业");
    const average = chartValues.length
      ? Math.round(chartValues.reduce((sum, value) => sum + value, 0) / chartValues.length)
      : 0;
    return `
      ${pageHead("成绩中心", "查看单门课程历次作业成绩、总分与班级排名参考")}
      <section class="gpa-card">
        <div class="gpa-number"><strong>${state.academic.gpa.toFixed(2)}</strong><span>平均学分绩点</span></div>
        <div class="gpa-metrics">
          <div><strong>${state.academic.earnedCredits}</strong><span>已获学分</span></div>
          <div><strong>${state.academic.termCredits}</strong><span>本学期学分</span></div>
          <div><strong>${state.academic.rank}/${state.academic.classSize}</strong><span>班级排名参考</span></div>
        </div>
      </section>
      <div class="two-col section-gap">
        <div class="stack">
          ${
            courses
              .map((course) => {
                const courseAssignments = state.assignments.filter(
                  (assignment) =>
                    assignment.courseId === course.id && assignment.status === "published",
                );
                const courseSubmissions = courseAssignments
                  .map((assignment) => ({
                    assignment,
                    submission: submissionFor(assignment.id, user.id),
                  }))
                  .filter((item) => item.submission);
                const scored = courseSubmissions.filter((item) => item.submission.score !== null);
                const total = scored.reduce(
                  (sum, item) => sum + Number(item.submission.score || 0),
                  0,
                );
                const maxTotal = scored.reduce(
                  (sum, item) => sum + Number(item.assignment.maxScore || 0),
                  0,
                );
                const courseAverage =
                  scored.length > 0
                    ? Math.round(
                        scored.reduce(
                          (sum, item) =>
                            sum +
                            (Number(item.submission.score || 0) /
                              Math.max(Number(item.assignment.maxScore || 100), 1)) *
                              100,
                          0,
                        ) / scored.length,
                      )
                    : null;
                return `
                  <section class="course-grade-card">
                    <div class="course-grade-head">
                      <div><h3>${esc(course.name)}</h3><p>${esc(course.code)} · ${esc(course.property)} · ${esc(course.credit)} 学分</p></div>
                      <div class="grade-total">${courseAverage ?? "—"}<span>${courseAverage !== null ? " 平均分" : " 暂无成绩"}</span></div>
                    </div>
                    <div class="grade-rows">
                      ${courseAssignments
                        .map((assignment) => {
                          const submission = submissionFor(assignment.id, user.id);
                          const score = submission?.score;
                          return `
                            <div class="grade-row">
                              <span title="${esc(assignment.title)}">${esc(assignment.title)}</span>
                              <div class="progress"><span style="width:${score !== null && score !== undefined ? Math.min(100, (Number(score) / assignment.maxScore) * 100) : 0}%"></span></div>
                              <strong>${score !== null && score !== undefined ? `${score}分` : submission ? (STATUS_LABELS[submission.status] || "待评分") : "未提交"}</strong>
                            </div>
                          `;
                        })
                        .join("")}
                    </div>
                    <div class="info-row" style="margin-top:14px;padding-top:12px;border-top:1px solid var(--line)"><span>已得分 / 已公布满分</span><strong>${scored.length ? `${total} / ${maxTotal}` : "暂无可统计成绩"}</strong></div>
                  </section>
                `;
              })
              .join("")
          }
        </div>
        <aside class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>作业成绩趋势</h3><p>已批阅作业的原始分</p></div><span class="badge">平均 ${average} 分</span></div>
            <div class="chart-shell">${lineChart(chartValues, chartLabels)}</div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>学业信息</h3><p>参考教务系统常用栏目</p></div></div>
            <div class="resource-list">
              ${adminQuickLink("calendar", "本学期课表", "查看上课时间、地点与个人课表", "#/student/academic")}
              ${adminQuickLink("file", "考试安排", "查看已发布的考试时间与座位", "#/student/academic")}
              ${adminQuickLink("info", "课程属性说明", "必修、限选与任选信息", "#/student/courses")}
            </div>
          </section>
          <section class="status-banner blue">
            ${icon("info")}
            <div>排名为演示数据，仅作参考。正式学分、成绩与排名以学校教务系统为准。</div>
          </section>
        </aside>
      </div>
    `;
  }

  function renderQuestionCard(question, withActions = true) {
    const user = currentUser();
    const student = userById(question.studentId);
    const course = courseById(question.courseId);
    const assignment = assignmentById(question.assignmentId);
    const liked = question.likes?.includes(user.id);
    const reply = question.replies?.[0];
    return `
      <article class="question-card" id="question-${question.id}" style="box-shadow:none">
        <div class="question-head">
          <span class="avatar sm">${esc(student?.name.slice(-1) || "问")}</span>
          <div class="question-head-copy">
            <strong>${esc(student?.name || "学生")} ${question.pinned ? `<span class="badge">${icon("pin")} 精华</span>` : ""}</strong>
            <time>${esc(course?.name || "课程")}${assignment ? ` · ${esc(assignment.title)}` : ""} · ${relativeTime(question.createdAt)}</time>
          </div>
          ${withActions && user.role === "teacher" ? `<button class="icon-btn plain" type="button" data-action="pin-question" data-id="${question.id}" title="${question.pinned ? "取消置顶" : "置顶问题"}">${icon("pin")}</button>` : ""}
        </div>
        <p class="question-text">${esc(question.content)}</p>
        ${
          reply
            ? `<div class="answer-box"><strong>${icon("check")} ${esc(userById(reply.teacherId)?.name || "教师")} 回复</strong><p>${esc(reply.content)}</p></div>`
            : `<div class="status-banner warn" style="margin:12px 0 0 43px">${icon("clock")}<div>问题已提交，等待授课教师回复。</div></div>`
        }
        ${
          withActions
            ? `<div class="question-actions">
                <button class="like-btn" type="button" data-action="like-question" data-id="${question.id}" ${user.role === "teacher" ? "disabled" : ""}>${icon("star")} ${liked ? "已关注" : "有帮助"} ${question.likes?.length || 0}</button>
                ${
                  user.role === "teacher"
                    ? `<button class="btn sm secondary" type="button" data-action="reply-question" data-id="${question.id}">${icon("message")} ${reply ? "补充回复" : "回复学生"}</button>`
                    : `<span class="muted" style="font-size:9px">${question.replies?.length ? `${question.replies.length} 条教师回复` : "尚未回复"}</span>`
                }
              </div>`
            : ""
        }
      </article>
    `;
  }

  function renderQuestionsPage() {
    const user = currentUser();
    const courses = user.role === "student" ? studentCourses(user) : teacherCourses(user.id);
    const courseIds = new Set(courses.map((course) => course.id));
    const questions = state.questions
      .filter((question) => courseIds.has(question.courseId))
      .sort((a, b) => Number(b.pinned) - Number(a.pinned) || new Date(b.createdAt) - new Date(a.createdAt));
    const unanswered = questions.filter((question) => !question.replies?.length).length;
    return `
      ${pageHead(
        user.role === "student" ? "答疑互助" : "课程答疑",
        user.role === "student"
          ? `围绕具体课程与作业向教师提问，共 ${questions.length} 个讨论`
          : `${unanswered} 个问题等待回复，可置顶共性问题`,
        user.role === "student"
          ? `<button class="btn" type="button" data-action="ask-question">${icon("plus")} 我要提问</button>`
          : "",
      )}
      <div class="two-col">
        <div class="question-list" style="gap:11px">
          ${questions.map((question) => renderQuestionCard(question, true)).join("") || emptyState("还没有课程提问。", "message")}
        </div>
        <aside class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>答疑说明</h3><p>更高效地获得教师回复</p></div></div>
            <div class="panel-body">
              <div class="info-list">
                <div class="info-row"><span>关联信息</span><strong>提问时选择课程与作业</strong></div>
                <div class="info-row"><span>隐私范围</span><strong>课程内可见</strong></div>
                <div class="info-row"><span>共性问题</span><strong>教师可置顶展示</strong></div>
                <div class="info-row"><span>回复提醒</span><strong>发送站内消息</strong></div>
              </div>
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>待回复问题</h3><p>${unanswered} 个</p></div></div>
            <div class="resource-list">
              ${questions
                .filter((question) => !question.replies?.length)
                .slice(0, 4)
                .map(
                  (question) => `
                    <button class="resource-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-action="${user.role === "teacher" ? "reply-question" : "scroll-to-question"}" data-id="${question.id}">
                      <span class="resource-icon">${icon("message")}</span>
                      <span class="resource-copy"><strong>${esc(question.content)}</strong><span>${esc(userById(question.studentId)?.name || "学生")} · ${relativeTime(question.createdAt)}</span></span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("") || emptyState("所有问题都已回复。", "check")}
            </div>
          </section>
          <section class="status-banner">
            ${icon("info")}
            <div>互动数据仅对相关课程的教师与学生可见，学生不能查看他人提交与成绩。</div>
          </section>
        </aside>
      </div>
    `;
  }

  function renderMessagesPage() {
    const user = currentUser();
    const notifications = state.notifications
      .filter((item) => item.userId === user.id)
      .sort((a, b) => new Date(b.createdAt) - new Date(a.createdAt));
    const announcements = activeAnnouncements(user.role);
    const unread = notifications.filter((item) => !item.read).length;
    return `
      ${pageHead(
        "通知消息",
        `${unread} 条未读消息 · ${announcements.length} 条生效公告`,
        `<button class="btn secondary" type="button" data-action="mark-all-read">${icon("check")} 全部已读</button>`,
      )}
      <div class="two-col">
        <div class="notification-page-list">
          ${notifications
            .map((item) => {
              const iconName =
                item.type === "deadline"
                  ? "clock"
                  : item.type === "grade"
                    ? "chart"
                    : item.type === "question"
                      ? "message"
                      : item.type === "resource"
                        ? "folder"
                        : "bell";
              return `
                <article class="notification-card ${item.read ? "" : "unread"}">
                  <span class="notify-icon ${item.type === "deadline" ? "warn" : item.type === "submit" ? "blue" : ""}">${icon(iconName)}</span>
                  <div class="notification-copy">
                    <strong>${esc(item.title)}</strong>
                    <p>${esc(item.message)}</p>
                    <time>${formatDateTime(item.createdAt)}</time>
                  </div>
                  ${!item.read ? '<span class="unread-dot"></span>' : ""}
                  <button class="btn ghost sm nowrap" type="button" data-action="open-notification" data-id="${item.id}">查看</button>
                </article>
              `;
            })
            .join("") || emptyState("暂无个人消息。", "message")}
        </div>
        <aside class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>校园公告</h3><p>当前生效的教学与系统通知</p></div></div>
            <div class="notice-list">
              ${announcements
                .map(
                  (item) => `
                    <button class="notice-item" type="button" style="width:100%;border-left:0;border-right:0;border-bottom:0;background:transparent;text-align:left"
                      data-action="open-announcement" data-id="${item.id}">
                      <span class="notice-dot"></span>
                      <span class="notice-copy"><strong>${esc(item.title)}</strong><span>${formatDateTime(item.startAt)} 生效</span></span>
                      ${icon("arrow")}
                    </button>
                  `,
                )
                .join("") || emptyState("暂无有效公告。", "bell")}
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>消息设置</h3><p>演示环境仅使用站内消息</p></div></div>
            <div class="panel-body">
              <div class="info-list">
                <div class="info-row"><span>作业截止提醒</span><strong>已开启</strong></div>
                <div class="info-row"><span>批阅结果提醒</span><strong>已开启</strong></div>
                <div class="info-row"><span>教师回复提醒</span><strong>已开启</strong></div>
                <div class="info-row"><span>短信 / 微信推送</span><strong>原型不接入</strong></div>
              </div>
            </div>
          </section>
        </aside>
      </div>
    `;
  }

  function renderProfilePage() {
    const user = currentUser();
    const courses = user.role === "student" ? studentCourses(user) : teacherCourses(user.id);
    const roleDescription =
      user.role === "student"
        ? `${user.grade || ""} · ${user.major || ""} · ${user.className || ""}`
        : `${user.department || ""} · ${user.title || ROLE_LABELS[user.role]}`;
    const menuItems =
      user.role === "student"
        ? [
            ["calendar", "学业信息", "课表、考试安排与学分绩点", "#/student/academic"],
            ["chart", "成绩中心", "作业成绩与课程反馈", "#/student/grades"],
            ["bell", "通知消息", "截止、退回与批阅提醒", "#/student/messages"],
          ]
        : user.role === "teacher"
          ? [
              ["book", "我的课程", "课程简介与教学班", "#/teacher/courses"],
              ["chart", "学情分析", "缺交、迟交与成绩预警", "#/teacher/analytics"],
              ["bell", "通知消息", "学生提交与课程互动", "#/teacher/messages"],
            ]
          : [
              ["users", "用户与权限", "账号、角色与状态管理", "#/admin/users"],
              ["bell", "系统公告", "公告发布与生效时间", "#/admin/announcements"],
              ["settings", "系统设置", "学期与上传安全策略", "#/admin/settings"],
            ];
    return `
      ${pageHead("个人中心", "管理个人资料、安全设置与常用业务入口")}
      <div class="two-col">
        <div class="stack">
          <section class="profile-hero">
            <span class="avatar lg">${esc(user.name.slice(-1))}</span>
            <div class="profile-copy">
              <h1>${esc(user.name)}</h1>
              <p>${esc(roleDescription)}</p>
              <div class="profile-tags"><span>${esc(ROLE_LABELS[user.role])}</span><span>${esc(user.id)}</span><span>账号正常</span></div>
            </div>
            <span class="badge" style="background:rgba(255,255,255,.14);color:white">${esc(state.settings.dataMode)}</span>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>账号信息</h3><p>演示数据均为虚构内容</p></div></div>
            <div class="panel-body profile-info-grid">
              <div class="profile-info-item"><span>账号 / 学工号</span><strong>${esc(user.id)}</strong></div>
              <div class="profile-info-item"><span>所属单位</span><strong>${esc(user.department || "—")}</strong></div>
              <div class="profile-info-item"><span>${user.role === "student" ? "专业班级" : "职称 / 角色"}</span><strong>${esc(user.role === "student" ? user.className || "—" : user.title || ROLE_LABELS[user.role])}</strong></div>
              <div class="profile-info-item"><span>${user.role === "student" ? "本学期课程" : "负责课程"}</span><strong>${courses.length} 门</strong></div>
              <div class="profile-info-item"><span>联系电话（虚构）</span><strong>${esc(user.phone || "—")}</strong></div>
              <div class="profile-info-item"><span>最近登录</span><strong>刚刚</strong></div>
            </div>
          </section>
        </div>
        <aside class="stack">
          <div class="profile-menu">
            ${menuItems
              .map(
                ([iconName, title, subtitle, path]) => `
                  <button class="profile-menu-item" type="button" data-route="${path}">
                    <span class="profile-menu-icon">${icon(iconName)}</span>
                    <div><strong>${esc(title)}</strong><small>${esc(subtitle)}</small></div>
                    ${icon("arrow")}
                  </button>
                `,
              )
              .join("")}
          </div>
          <section class="panel">
            <div class="panel-head"><div><h3>安全与隐私</h3><p>原型安全策略说明</p></div></div>
            <div class="panel-body">
              <div class="info-list">
                <div class="info-row"><span>登录验证</span><strong>账号 + 密码</strong></div>
                <div class="info-row"><span>权限控制</span><strong>按角色与课程隔离</strong></div>
                <div class="info-row"><span>附件限制</span><strong>不超过 ${state.settings.maxUploadMB}MB</strong></div>
                <div class="info-row"><span>敏感操作</span><strong>二次确认</strong></div>
              </div>
            </div>
          </section>
          <button class="btn secondary full" type="button" data-action="logout">${icon("logout")} 退出登录</button>
          <button class="btn ghost full" type="button" data-action="reset-demo">${icon("refresh")} 重置演示数据</button>
        </aside>
      </div>
    `;
  }

  function renderAcademicPage() {
    const user = currentUser();
    const scheduleMap = new Map();
    state.academic.schedule.forEach((item) => scheduleMap.set(`${item.day}-${item.period}`, item));
    return `
      ${breadcrumb([{ label: "个人中心", path: "#/student/profile" }, { label: "学业信息" }])}
      ${pageHead("学业信息", "课表、考试与学分信息参考教务系统常用设置")}
      <section class="gpa-card">
        <div class="gpa-number"><strong>${state.academic.gpa.toFixed(2)}</strong><span>平均学分绩点</span></div>
        <div class="gpa-metrics">
          <div><strong>${state.academic.earnedCredits}/${state.academic.totalCredits}</strong><span>已获 / 毕业要求学分</span></div>
          <div><strong>${state.academic.termCredits}</strong><span>本学期修读学分</span></div>
          <div><strong>${state.academic.rank}</strong><span>班内排名参考</span></div>
        </div>
      </section>
      <div class="two-col section-gap">
        <section class="panel">
          <div class="panel-head"><div><h3>本学期个人课表</h3><p>${esc(state.settings.term)} · 雁山校区</p></div><span class="badge">第 12 教学周</span></div>
          <div class="panel-body timetable-wrap">
            <table class="timetable">
              <thead><tr><th>节次</th>${["周一", "周二", "周三", "周四", "周五"].map((day) => `<th>${day}</th>`).join("")}</tr></thead>
              <tbody>
                ${TERM_PERIODS.map(
                  (period) => `
                    <tr>
                      <th>${period}</th>
                      ${[1, 2, 3, 4, 5]
                        .map((day) => {
                          const item = scheduleMap.get(`${day}-${period}`);
                          const course = item ? courseById(item.courseId) : null;
                          return item
                            ? `<td class="has-class" style="--class-soft:${course?.tint};--class-color:${course?.color}"><strong>${esc(course?.name || "课程")}</strong><span>${esc(item.room)}</span></td>`
                            : "<td></td>";
                        })
                        .join("")}
                    </tr>
                  `,
                ).join("")}
              </tbody>
            </table>
          </div>
        </section>
        <aside class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>考试安排</h3><p>已发布的课程考核</p></div></div>
            <div class="panel-body exam-list">
              ${state.academic.exams
                .map((exam) => {
                  const course = courseById(exam.courseId);
                  const date = parseDate(exam.date);
                  return `
                    <div class="exam-item">
                      <div class="exam-date"><strong>${date?.getDate() || "—"}</strong><span>${date ? `${date.getMonth() + 1}月` : ""}</span></div>
                      <div><strong>${esc(course?.name || "课程")}</strong><span>${esc(exam.time)} · ${esc(exam.room)} · 座位 ${esc(exam.seat)}</span></div>
                    </div>
                  `;
                })
                .join("") || emptyState("暂无考试安排。", "calendar")}
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>课程属性</h3><p>参考教务系统显示规则</p></div></div>
            <div class="panel-body">
              <div class="chip-row"><span class="badge">必修</span><span class="badge warn">限选</span><span class="badge gray">任选</span></div>
              <p class="muted" style="margin-top:12px;font-size:10px;line-height:1.7">本平台仅展示课程属性，不提供正式选课、重修报名、缓考申请等教务业务。</p>
            </div>
          </section>
          <section class="status-banner blue">
            ${icon("info")}
            <div>课表、考试与学分数据为演示信息，若与教务系统不一致，请以学校官方系统为准。</div>
          </section>
        </aside>
      </div>
    `;
  }

  function renderUsersPage() {
    const users = state.users;
    const teachers = users.filter((user) => user.role === "teacher").length;
    const students = users.filter((user) => user.role === "student").length;
    const disabled = users.filter((user) => user.status !== "active").length;
    return `
      ${pageHead(
        "用户与权限",
        `维护教师、学生与管理员账号，共 ${users.length} 个账号`,
        `<div class="cluster">
          <button class="btn secondary" type="button" data-action="import-users">${icon("upload")} 批量导入</button>
          <button class="btn" type="button" data-action="open-user-modal">${icon("plus")} 新增用户</button>
        </div>`,
      )}
      <div class="metric-grid" style="margin-bottom:18px">
        ${metricCard("users", "账号总数", users.length, `${teachers} 教师 · ${students} 学生`, "var(--brand-soft)", "var(--brand-strong)")}
        ${metricCard("user", "学生账号", students, "可以分配班级与课程", "var(--blue-soft)", "var(--blue)")}
        ${metricCard("book", "教师账号", teachers, "只能管理本人课程", "var(--violet-soft)", "var(--violet)")}
        ${metricCard("lock", "停用账号", disabled, disabled ? "账号无法登录" : "当前全部正常", "var(--warn-soft)", "#b46d18")}
      </div>
      <div class="toolbar">
        <div class="search-box">
          ${icon("search")}
          <input class="input" id="user-search" type="search" placeholder="搜索姓名、账号或班级" data-live-filter="users" />
        </div>
        <select class="select" style="max-width:150px" id="user-role-filter" data-live-filter="user-role">
          <option value="all">全部角色</option>
          <option value="student">学生</option>
          <option value="teacher">教师</option>
          <option value="admin">管理员</option>
        </select>
      </div>
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>用户</th><th>角色</th><th>班级 / 单位</th><th>状态</th><th>联系方式</th><th>操作</th></tr></thead>
          <tbody>
            ${users
              .map((user) => {
                const searchText = [user.name, user.id, user.className, user.department, user.role]
                  .filter(Boolean)
                  .join(" ");
                return `
                  <tr data-user-row data-role="${user.role}" data-search="${esc(searchText.toLowerCase())}">
                    <td><div class="table-person"><span class="avatar sm ${user.role === "teacher" ? "blue" : user.role === "admin" ? "orange" : ""}">${esc(user.name.slice(-1))}</span><span><strong>${esc(user.name)}</strong><span>${esc(user.id)}</span></span></div></td>
                    <td><span class="badge ${user.role === "admin" ? "warn" : user.role === "teacher" ? "blue" : ""}">${ROLE_LABELS[user.role]}</span></td>
                    <td>${esc(user.role === "student" ? user.className || "未分班" : user.department || "—")}</td>
                    <td><span class="badge ${user.status === "active" ? "" : "gray"}">${user.status === "active" ? "正常" : "停用"}</span></td>
                    <td>${esc(user.phone || "—")}</td>
                    <td>
                      <div class="table-actions">
                        <button class="icon-btn" type="button" title="编辑" data-action="open-user-modal" data-id="${user.id}">${icon("edit")}</button>
                        <button class="icon-btn" type="button" title="重置密码" data-action="reset-user-password" data-id="${user.id}">${icon("lock")}</button>
                        <button class="icon-btn" type="button" title="${user.status === "active" ? "停用" : "启用"}" data-action="toggle-user-status" data-id="${user.id}">${icon(user.status === "active" ? "eye" : "check")}</button>
                        <button class="icon-btn delete" type="button" title="删除" data-action="delete-user" data-id="${user.id}">${icon("trash")}</button>
                      </div>
                    </td>
                  </tr>
                `;
              })
              .join("")}
          </tbody>
        </table>
      </div>
      <p class="mobile-scroll-hint">表格支持左右滑动查看完整字段</p>
      <section class="status-banner blue" style="margin-top:18px">
        ${icon("lock")}
        <div>敏感操作需要二次确认。学生不能查看他人提交和成绩；教师只能管理本人授课课程；管理员不直接修改学生成绩。</div>
      </section>
    `;
  }

  function renderClassesPage() {
    const classes = state.classes;
    return `
      ${pageHead(
        "班级管理",
        `维护 ${classes.length} 个教学班及教师归属`,
        `<button class="btn" type="button" data-action="open-class-modal">${icon("plus")} 新增班级</button>`,
      )}
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>班级名称</th><th>专业 / 年级</th><th>班主任 / 教师</th><th>人数</th><th>主要教室</th><th>操作</th></tr></thead>
          <tbody>
            ${classes
              .map((item) => {
                const teacher = userById(item.teacherId);
                const liveStudents = state.users.filter(
                  (user) => user.role === "student" && user.classId === item.id,
                ).length;
                return `
                  <tr>
                    <td><strong>${esc(item.name)}</strong><br /><span class="muted" style="font-size:9px">${esc(item.id)}</span></td>
                    <td>${esc(item.major)} · ${esc(item.grade)}</td>
                    <td>${esc(teacher?.name || "未分配")}</td>
                    <td>${item.studentCount} <span class="muted">（演示 ${liveStudents}）</span></td>
                    <td>${esc(item.room)}</td>
                    <td><div class="table-actions">
                      <button class="icon-btn" type="button" title="编辑" data-action="open-class-modal" data-id="${item.id}">${icon("edit")}</button>
                      <button class="icon-btn delete" type="button" title="删除" data-action="delete-class" data-id="${item.id}">${icon("trash")}</button>
                    </div></td>
                  </tr>
                `;
              })
              .join("")}
          </tbody>
        </table>
      </div>
      <p class="mobile-scroll-hint">表格支持左右滑动查看完整字段</p>
    `;
  }

  function announcementStatus(item) {
    const now = Date.now();
    if (item.status === "offline") return `<span class="badge gray">已下架</span>`;
    if (new Date(item.startAt).getTime() > now) return `<span class="badge warn">待生效</span>`;
    if (item.endAt && new Date(item.endAt).getTime() < now)
      return `<span class="badge gray">已过期</span>`;
    return `<span class="badge">生效中</span>`;
  }

  function renderAnnouncementsPage() {
    const announcements = [...state.announcements].sort(
      (a, b) => new Date(b.createdAt) - new Date(a.createdAt),
    );
    return `
      ${pageHead(
        "系统公告",
        "发布、编辑、下架教学与系统通知，可设置生效时间",
        `<button class="btn" type="button" data-action="open-announcement-modal">${icon("plus")} 发布公告</button>`,
      )}
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>公告标题</th><th>受众</th><th>生效时间</th><th>结束时间</th><th>状态</th><th>操作</th></tr></thead>
          <tbody>
            ${announcements
              .map(
                (item) => `
                  <tr>
                    <td><div style="max-width:340px"><strong>${esc(item.title)}</strong><div class="muted" style="font-size:9px;margin-top:2px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap">${esc(item.content)}</div></div></td>
                    <td><span class="badge gray">${item.audience === "all" ? "全体用户" : item.audience === "teacher" ? "教师" : "学生"}</span></td>
                    <td>${formatDateTime(item.startAt)}</td>
                    <td>${formatDateTime(item.endAt)}</td>
                    <td>${announcementStatus(item)}</td>
                    <td><div class="table-actions">
                      <button class="icon-btn" type="button" title="编辑" data-action="open-announcement-modal" data-id="${item.id}">${icon("edit")}</button>
                      <button class="icon-btn" type="button" title="${item.status === "offline" ? "上架" : "下架"}" data-action="toggle-announcement" data-id="${item.id}">${icon(item.status === "offline" ? "eye" : "trash")}</button>
                    </div></td>
                  </tr>
                `,
              )
              .join("")}
          </tbody>
        </table>
      </div>
      <p class="mobile-scroll-hint">表格支持左右滑动查看完整字段</p>
    `;
  }

  function renderSettingsPage() {
    const settings = state.settings;
    return `
      ${pageHead("系统设置", "配置学校信息、学期范围与文件上传安全策略")}
      <form class="form-card" data-form="settings">
        <section class="form-section">
          <div class="form-section-title"><span>01</span>平台信息</div>
          <div class="form-grid">
            <label class="field"><span>学校名称</span><input class="input" name="schoolName" value="${esc(settings.schoolName)}" required /></label>
            <label class="field"><span>平台名称</span><input class="input" name="platformName" value="${esc(settings.platformName)}" required /></label>
            <label class="field span-2"><span>当前学期</span><input class="input" name="term" value="${esc(settings.term)}" required /></label>
          </div>
        </section>
        <section class="form-section">
          <div class="form-section-title"><span>02</span>安全与文件策略</div>
          <div class="form-grid">
            <label class="field"><span>单个附件上限（MB）</span><input class="input" name="maxUploadMB" type="number" min="1" max="50" value="${settings.maxUploadMB}" required /></label>
            <label class="field"><span>允许文件类型</span><input class="input" name="allowedTypes" value="${esc(settings.allowedTypes)}" required /></label>
            <label class="field span-2"><span>数据模式</span><input class="input" name="dataMode" value="${esc(settings.dataMode)}" readonly /></label>
          </div>
        </section>
        <div class="status-banner warn">
          ${icon("lock")}
          <div>作业要求建议将附件限制在 50MB 以内。真实部署时还需在服务端校验 MIME、文件扩展名、文件头，并隔离存储上传文件。</div>
        </div>
        <div class="form-actions">
          <button class="btn secondary" type="button" data-action="reset-demo">${icon("refresh")} 重置演示数据</button>
          <button class="btn" type="submit">${icon("check")} 保存设置</button>
        </div>
      </form>
    `;
  }

  function renderAnalyticsPage() {
    const user = currentUser();
    const courses = teacherCourses(user.id);
    const courseIds = new Set(courses.map((course) => course.id));
    const assignments = state.assignments.filter(
      (assignment) => courseIds.has(assignment.courseId) && assignment.status === "published",
    );
    const classes = state.classes.filter((item) => item.teacherId === user.id);
    const students = state.users.filter(
      (item) =>
        item.role === "student" &&
        classes.some((classItem) => classItem.id === item.classId) &&
        item.status === "active",
    );
    const rows = students
      .map((student) => {
        const eligibleAssignments = assignments.filter((assignment) => {
          const course = courseById(assignment.courseId);
          return course?.classIds.includes(student.classId);
        });
        const submissions = eligibleAssignments
          .map((assignment) => submissionFor(assignment.id, student.id))
          .filter(Boolean);
        const scored = submissions.filter((submission) => submission.score !== null);
        const average = scored.length
          ? Math.round(
              scored.reduce((sum, submission) => sum + Number(submission.score), 0) /
                scored.length,
            )
          : null;
        const late = submissions.filter((submission) => submission.status === "late").length;
        const missing = eligibleAssignments.filter(
          (assignment) => !submissionFor(assignment.id, student.id),
        ).length;
        const completion = eligibleAssignments.length
          ? Math.round((submissions.length / eligibleAssignments.length) * 100)
          : 100;
        let risk = "normal";
        if (missing >= 3 || (average !== null && average < 60)) risk = "high";
        else if (late > 0 || missing > 0 || (average !== null && average < 75)) risk = "medium";
        return {
          student,
          average,
          late,
          missing,
          completion,
          risk,
          classItem: classById(student.classId),
        };
      })
      .sort((a, b) => {
        const rank = { high: 0, medium: 1, normal: 2 };
        return rank[a.risk] - rank[b.risk] || a.completion - b.completion;
      });
    const warningCount = rows.filter((row) => row.risk !== "normal").length;
    const highRisk = rows.filter((row) => row.risk === "high").length;
    const totalSubmissions = state.submissions.filter((submission) =>
      assignments.some((assignment) => assignment.id === submission.assignmentId),
    );
    const graded = totalSubmissions.filter((submission) => submission.score !== null);
    const average = graded.length
      ? Math.round(
          graded.reduce((sum, submission) => sum + Number(submission.score), 0) / graded.length,
        )
      : 0;
    const assignmentAverages = assignments
      .filter((assignment) => courseIds.has(assignment.courseId))
      .map((assignment) => {
        const scores = state.submissions
          .filter((submission) => submission.assignmentId === assignment.id && submission.score !== null)
          .map((submission) => Number(submission.score));
        return {
          label: assignment.title,
          value: scores.length
            ? Math.round(scores.reduce((sum, score) => sum + score, 0) / scores.length)
            : 0,
        };
      });
    return `
      ${pageHead(
        "学情分析",
        "基于提交、迟交与已公布成绩识别需要关注的学生",
        `<button class="btn secondary" type="button" data-action="send-learning-reminder">${icon("bell")} 发送学习提醒</button>`,
      )}
      <div class="metric-grid" style="margin-bottom:18px">
        ${metricCard("users", "教学班学生", new Set(students.map((item) => item.id)).size, `${classes.length} 个教学班`, "var(--brand-soft)", "var(--brand-strong)")}
        ${metricCard("clipboard", "作业提交", totalSubmissions.length, `${graded.length} 份已批阅`, "var(--blue-soft)", "var(--blue)")}
        ${metricCard("chart", "平均成绩", `${average} 分`, "已公布成绩样本", "var(--violet-soft)", "var(--violet)")}
        ${metricCard("bell", "风险提示", warningCount, `${highRisk} 人高优先级`, "var(--warn-soft)", "#b46d18")}
      </div>
      <div class="two-col">
        <div class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>学生学情预警</h3><p>展示缺交、迟交与平均分低于阈值的记录</p></div><span class="badge warn">${warningCount} 人关注</span></div>
            <div class="table-wrap" style="border:0;border-radius:0;box-shadow:none">
              <table class="data-table" style="min-width:620px">
                <thead><tr><th>学生</th><th>班级</th><th>完成率</th><th>缺交</th><th>迟交</th><th>平均分</th><th>提示</th></tr></thead>
                <tbody>
                  ${rows
                    .map(
                      (row) => `
                        <tr>
                          <td><div class="table-person"><span class="avatar sm">${esc(row.student.name.slice(-1))}</span><strong>${esc(row.student.name)}</strong></div></td>
                          <td>${esc(row.classItem?.name || "—")}</td>
                          <td><div style="display:flex;align-items:center;gap:8px"><span>${row.completion}%</span><div class="progress" style="width:60px"><span style="width:${row.completion}%"></span></div></div></td>
                          <td>${row.missing}</td>
                          <td>${row.late}</td>
                          <td>${row.average ?? "—"}</td>
                          <td>${row.risk === "high" ? '<span class="badge danger">重点关注</span>' : row.risk === "medium" ? '<span class="badge warn">建议提醒</span>' : '<span class="badge">正常</span>'}</td>
                        </tr>
                      `,
                    )
                    .join("")}
                </tbody>
              </table>
            </div>
            <p class="mobile-scroll-hint">表格支持左右滑动查看完整字段</p>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>作业平均分</h3><p>已公布成绩按照作业统计</p></div></div>
            <div class="chart-shell">${lineChart(assignmentAverages.map((item) => item.value), assignmentAverages.map((item) => item.label))}</div>
          </section>
        </div>
        <aside class="stack">
          <section class="panel">
            <div class="panel-head"><div><h3>班级完成度</h3><p>已提交人数占应提交人数</p></div></div>
            <div class="panel-body class-bars">
              ${classes
                .map((item) => {
                  const classRows = rows.filter((row) => row.student.classId === item.id);
                  const completion = classRows.length
                    ? Math.round(classRows.reduce((sum, row) => sum + row.completion, 0) / classRows.length)
                    : 0;
                  return `<div><div class="class-bar-head"><strong>${esc(item.name)}</strong><span>${completion}%</span></div><div class="progress"><span style="width:${completion}%"></span></div></div>`;
                })
                .join("")}
            </div>
          </section>
          <section class="panel">
            <div class="panel-head"><div><h3>预警规则</h3><p>用于演示的教学规则</p></div></div>
            <div class="panel-body">
              <div class="info-list">
                <div class="info-row"><span>重点关注</span><strong>缺交 ≥ 3 项或均分 &lt; 60</strong></div>
                <div class="info-row"><span>建议提醒</span><strong>存在迟交/缺交或均分 &lt; 75</strong></div>
                <div class="info-row"><span>提醒方式</span><strong>站内消息</strong></div>
                <div class="info-row"><span>数据保护</span><strong>仅授课教师可见</strong></div>
              </div>
            </div>
          </section>
          <section class="status-banner blue">
            ${icon("info")}
            <div>学情预警用于辅助教学，不应作为自动处分或未经人工核实的结论。</div>
          </section>
        </aside>
      </div>
    `;
  }

  function modalFrame({ title, description = "", body, wide = false }) {
    return `
      <div class="modal-backdrop" data-action="modal-backdrop">
        <section class="modal ${wide ? "wide" : ""}" role="dialog" aria-modal="true" aria-label="${esc(title)}">
          <div class="modal-head">
            <div><h2>${esc(title)}</h2>${description ? `<p>${esc(description)}</p>` : ""}</div>
            <button class="icon-btn modal-close" type="button" data-action="close-modal" aria-label="关闭">${icon("plus")}</button>
          </div>
          <div class="modal-body">${body}</div>
        </section>
      </div>
    `;
  }

  function renderModal() {
    if (!uiState.modal) return "";
    const modal = uiState.modal;
    if (modal.type === "user-form") {
      const user = modal.id ? userById(modal.id) : null;
      const role = user?.role || "student";
      return modalFrame({
        title: user ? "编辑用户" : "新增用户",
        description: "账号角色决定可访问菜单与业务数据范围",
        wide: true,
        body: `
          <form data-form="user" data-id="${user?.id || ""}">
            <div class="form-grid">
              <label class="field"><span>账号 / 学工号</span><input class="input" name="id" value="${esc(user?.id || "")}" ${user ? "readonly" : ""} placeholder="例如 S202301099" required /></label>
              <label class="field"><span>姓名</span><input class="input" name="name" value="${esc(user?.name || "")}" placeholder="请输入姓名" required /></label>
              <label class="field"><span>角色</span><select class="select" name="role" ${user?.id === currentUser().id ? "disabled" : ""}>
                ${["student", "teacher", "admin"].map((item) => `<option value="${item}" ${role === item ? "selected" : ""}>${ROLE_LABELS[item]}</option>`).join("")}
              </select>${user?.id === currentUser().id ? `<input type="hidden" name="role" value="${role}" />` : ""}</label>
              <label class="field"><span>联系电话（虚构）</span><input class="input" name="phone" value="${esc(user?.phone || "")}" placeholder="仅用于演示展示" /></label>
              <label class="field"><span>所属单位</span><input class="input" name="department" value="${esc(user?.department || "")}" placeholder="学院或部门" required /></label>
              <label class="field"><span>学生班级 / 教师职称</span><input class="input" name="secondary" value="${esc(user?.role === "student" ? user.className || "" : user?.title || "")}" placeholder="按角色填写" /></label>
              <label class="field"><span>初始密码</span><input class="input" name="password" type="text" value="${user ? "" : "123456"}" ${user ? 'placeholder="留空表示不修改"' : "required"} /></label>
              <label class="field"><span>账号状态</span><select class="select" name="status"><option value="active" ${user?.status !== "disabled" ? "selected" : ""}>正常</option><option value="disabled" ${user?.status === "disabled" ? "selected" : ""}>停用</option></select></label>
            </div>
            <div class="modal-actions">
              <button class="btn secondary" type="button" data-action="close-modal">取消</button>
              <button class="btn" type="submit">${icon("check")} 保存用户</button>
            </div>
          </form>
        `,
      });
    }

    if (modal.type === "user-import") {
      return modalFrame({
        title: "批量导入用户",
        description: "每行一个账号，导入后统一使用初始密码 123456",
        wide: true,
        body: `
          <form data-form="import-users">
            <label class="field">
              <span>导入数据</span>
              <textarea class="textarea" name="rows" style="min-height:230px;font-family:Consolas,monospace;font-size:12px" placeholder="格式：账号,姓名,角色,班级ID/职称,学院
S202301099,李知夏,student,C01,计算机科学与工程学院
T202301099,郑航,teacher,讲师,计算机科学与工程学院" required></textarea>
            </label>
            <div class="status-banner" style="margin-top:14px">${icon("info")}<div>支持英文逗号或中文逗号分隔。角色填写 student、teacher 或 admin；学生建议同时填写 C01、C02 等班级 ID。</div></div>
            <div class="modal-actions">
              <button class="btn secondary" type="button" data-action="close-modal">取消</button>
              <button class="btn" type="submit">${icon("upload")} 开始导入</button>
            </div>
          </form>
        `,
      });
    }

    if (modal.type === "class-form") {
      const item = modal.id ? classById(modal.id) : null;
      return modalFrame({
        title: item ? "编辑班级" : "新增班级",
        description: "班级将用于课程可见范围与作业通知",
        body: `
          <form data-form="class" data-id="${item?.id || ""}">
            <div class="form-grid">
              <label class="field span-2"><span>班级名称</span><input class="input" name="name" value="${esc(item?.name || "")}" required /></label>
              <label class="field"><span>专业</span><input class="input" name="major" value="${esc(item?.major || "")}" required /></label>
              <label class="field"><span>年级</span><input class="input" name="grade" value="${esc(item?.grade || "2023级")}" required /></label>
              <label class="field"><span>负责教师</span><select class="select" name="teacherId">${state.users.filter((user) => user.role === "teacher").map((teacher) => `<option value="${teacher.id}" ${item?.teacherId === teacher.id ? "selected" : ""}>${esc(teacher.name)}</option>`).join("")}</select></label>
              <label class="field"><span>班级人数</span><input class="input" name="studentCount" type="number" min="1" max="200" value="${item?.studentCount || 40}" required /></label>
              <label class="field span-2"><span>主要教室</span><input class="input" name="room" value="${esc(item?.room || "")}" required /></label>
            </div>
            <div class="modal-actions"><button class="btn secondary" type="button" data-action="close-modal">取消</button><button class="btn" type="submit">${icon("check")} 保存班级</button></div>
          </form>
        `,
      });
    }

    if (modal.type === "announcement-form") {
      const item = modal.id ? state.announcements.find((entry) => entry.id === modal.id) : null;
      return modalFrame({
        title: item ? "编辑公告" : "发布公告",
        description: "公告在生效时间后自动展示给所选用户",
        wide: true,
        body: `
          <form data-form="announcement" data-id="${item?.id || ""}">
            <div class="form-grid">
              <label class="field span-2"><span>公告标题</span><input class="input" name="title" value="${esc(item?.title || "")}" required /></label>
              <label class="field"><span>受众</span><select class="select" name="audience">
                <option value="all" ${item?.audience === "all" ? "selected" : ""}>全体用户</option>
                <option value="student" ${item?.audience === "student" ? "selected" : ""}>仅学生</option>
                <option value="teacher" ${item?.audience === "teacher" ? "selected" : ""}>仅教师</option>
              </select></label>
              <label class="field"><span>状态</span><select class="select" name="status"><option value="published" ${item?.status !== "offline" ? "selected" : ""}>发布 / 定时生效</option><option value="offline" ${item?.status === "offline" ? "selected" : ""}>下架</option></select></label>
              <label class="field"><span>生效时间</span><input class="input" name="startAt" type="datetime-local" value="${esc(item?.startAt || toLocalISO(new Date()))}" required /></label>
              <label class="field"><span>结束时间（可选）</span><input class="input" name="endAt" type="datetime-local" value="${esc(item?.endAt || "")}" /></label>
              <label class="field span-2"><span>公告内容</span><textarea class="textarea" name="content" style="min-height:150px" required>${esc(item?.content || "")}</textarea></label>
            </div>
            <div class="modal-actions"><button class="btn secondary" type="button" data-action="close-modal">取消</button><button class="btn" type="submit">${icon("bell")} 保存公告</button></div>
          </form>
        `,
      });
    }

    if (modal.type === "ask-question") {
      const user = currentUser();
      const courses = studentCourses(user);
      const courseId =
        modal.courseId && courses.some((course) => course.id === modal.courseId)
          ? modal.courseId
          : courses[0]?.id;
      const courseAssignments = assignmentsForCourse(courseId);
      return modalFrame({
        title: "发起课程提问",
        description: "提问将关联具体课程，教师回复后会发送站内提醒",
        body: `
          <form data-form="question">
            <div class="field"><label for="question-course">关联课程</label>
              <select class="select" id="question-course" name="courseId" data-change-action="question-course">
                ${courses.map((course) => `<option value="${course.id}" ${course.id === courseId ? "selected" : ""}>${esc(course.name)}</option>`).join("")}
              </select>
            </div>
            <div class="field" style="margin-top:14px"><label for="question-assignment">关联作业（可选）</label>
              <select class="select" id="question-assignment" name="assignmentId">
                <option value="">不关联具体作业</option>
                ${courseAssignments.map((assignment) => `<option value="${assignment.id}" ${assignment.id === modal.assignmentId ? "selected" : ""}>${esc(assignment.title)}</option>`).join("")}
              </select>
            </div>
            <div class="field" style="margin-top:14px"><label for="question-content">问题内容</label>
              <textarea class="textarea" id="question-content" name="content" placeholder="请描述已经尝试过的方法和具体疑问..." required></textarea>
            </div>
            <div class="modal-actions"><button class="btn secondary" type="button" data-action="close-modal">取消</button><button class="btn" type="submit">${icon("message")} 提交问题</button></div>
          </form>
        `,
      });
    }

    if (modal.type === "reply-question") {
      const question = state.questions.find((item) => item.id === modal.id);
      if (!question) return "";
      return modalFrame({
        title: question.replies?.length ? "补充教师回复" : "回复学生问题",
        description: `${userById(question.studentId)?.name || "学生"} · ${courseById(question.courseId)?.name || "课程"}`,
        body: `
          <div class="question-card" style="box-shadow:none;margin-bottom:16px">${renderQuestionCard(question, false)}</div>
          <form data-form="reply" data-id="${question.id}">
            <label class="field"><span>教师回复</span><textarea class="textarea" name="content" placeholder="请给出明确、可操作的答复..." required>${esc(question.replies?.[0]?.content || "")}</textarea></label>
            <div class="modal-actions"><button class="btn secondary" type="button" data-action="close-modal">取消</button><button class="btn" type="submit">${icon("message")} 发送回复</button></div>
          </form>
        `,
      });
    }

    if (modal.type === "resource-version") {
      const resource = resourceById(modal.id);
      if (!resource) return "";
      return modalFrame({
        title: "更新资料版本",
        description: resource.title,
        body: `
          <form data-form="resource-version" data-id="${resource.id}">
            <div class="form-grid">
              <label class="field"><span>新版本号</span><input class="input" name="version" value="v${nextVersion(resource.version)}" pattern="v[0-9]+\\.[0-9]+" required /></label>
              <label class="field"><span>可见范围</span><input class="input" value="${resource.visibleClassIds.length} 个班级" readonly /></label>
              <label class="field span-2"><span>版本说明</span><textarea class="textarea" name="summary" style="min-height:90px" required>${esc(resource.summary)}</textarea></label>
              <label class="field span-2"><span>替换文件（可选）</span><span class="file-drop" data-file-drop><input type="file" name="attachment" /><span class="resource-icon">${icon("upload")}</span><strong>${esc(resource.fileName)}</strong><span>不选择文件时继续使用当前文件元数据</span></span></label>
            </div>
            <div class="modal-actions"><button class="btn secondary" type="button" data-action="close-modal">取消</button><button class="btn" type="submit">${icon("refresh")} 发布新版本</button></div>
          </form>
        `,
      });
    }

    if (modal.type === "edit-course") {
      const course = modal.id ? courseById(modal.id) : null;
      if (modal.id && !course) return "";
      return modalFrame({
        title: course ? "编辑课程信息" : "新增课程",
        description: course ? course.name : "创建本人授课课程并选择对应教学班",
        wide: true,
        body: `
          <form data-form="course" data-id="${course?.id || ""}">
            <div class="form-grid">
              <label class="field"><span>课程代码</span><input class="input" name="code" value="${esc(course?.code || "")}" placeholder="例如 CS2303" required /></label>
              <label class="field"><span>课程名称</span><input class="input" name="name" value="${esc(course?.name || "")}" required /></label>
              <label class="field"><span>课程属性</span><select class="select" name="property">${["专业必修", "专业选修", "通识必修", "通识选修", "任选"].map((item) => `<option ${course?.property === item ? "selected" : ""}>${item}</option>`).join("")}</select></label>
              <label class="field"><span>学分</span><input class="input" name="credit" type="number" min="0.5" max="10" step="0.5" value="${course?.credit || 2}" required /></label>
              <label class="field"><span>上课安排</span><input class="input" name="schedule" value="${esc(course?.schedule || "")}" placeholder="例如 周五 5-6节" required /></label>
              <label class="field"><span>上课地点</span><input class="input" name="room" value="${esc(course?.room || "")}" required /></label>
              <div class="field span-2"><span class="field-label">对应班级</span><div class="chip-row" style="padding:10px;border:1px solid var(--line);border-radius:11px">
                ${state.classes.filter((item) => item.teacherId === currentUser().id).map((item) => `<label class="checkbox"><input type="checkbox" name="classIds" value="${item.id}" ${course?.classIds.includes(item.id) ? "checked" : ""} /> ${esc(item.name)}</label>`).join("")}
              </div></div>
              <label class="field span-2"><span>课程简介</span><textarea class="textarea" name="intro" style="min-height:110px" required>${esc(course?.intro || "")}</textarea></label>
              <label class="field span-2"><span>教学大纲</span><textarea class="textarea" name="syllabus" style="min-height:140px" required>${esc(course?.syllabus || "")}</textarea></label>
            </div>
            <div class="modal-actions"><button class="btn secondary" type="button" data-action="close-modal">取消</button><button class="btn" type="submit">${icon("check")} ${course ? "保存课程" : "创建课程"}</button></div>
          </form>
        `,
      });
    }

    if (modal.type === "announcement-view") {
      const item = state.announcements.find((entry) => entry.id === modal.id);
      if (!item) return "";
      return modalFrame({
        title: "公告详情",
        body: `
          <div class="badge">${announcementStatus(item)}</div>
          <h2 style="margin-top:13px;font-size:21px">${esc(item.title)}</h2>
          <div class="reader-meta"><span>${formatDateTime(item.startAt)} 生效</span><span>${item.audience === "all" ? "全体用户" : item.audience === "teacher" ? "教师" : "学生"}</span></div>
          <div class="prose-block" style="border-top:1px solid var(--line);margin-top:15px">${esc(item.content)}</div>
          <div class="modal-actions"><button class="btn" type="button" data-action="close-modal">我知道了</button></div>
        `,
      });
    }

    return "";
  }

  function assignmentsForCourse(courseId) {
    return state.assignments
      .filter((assignment) => assignment.courseId === courseId && assignment.status === "published")
      .sort((a, b) => new Date(a.deadline) - new Date(b.deadline));
  }

  function nextVersion(version) {
    const match = String(version || "v1.0").match(/v(\d+)\.(\d+)/);
    if (!match) return "1.1";
    return `${Number(match[1])}.${Number(match[2]) + 1}`;
  }

  function fileMeta(form, fieldName = "attachment") {
    const input = form.elements.namedItem(fieldName);
    const file = input?.files?.[0] || null;
    if (!file) return null;
    return {
      file,
      name: file.name,
      size: humanFileSize(file.size),
      bytes: file.size,
      type: file.type || file.name.split(".").pop(),
    };
  }

  function humanFileSize(bytes) {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KB`;
    return `${(bytes / (1024 * 1024)).toFixed(1)} MB`;
  }

  function validateFile(file, required = false) {
    if (!file) {
      if (required) throw new Error("请选择需要提交的文件。");
      return null;
    }
    const maxBytes = Number(state.settings.maxUploadMB || 50) * 1024 * 1024;
    if (file.bytes > maxBytes) {
      throw new Error(`文件不能超过 ${state.settings.maxUploadMB}MB。`);
    }
    const allowedExtensions = [
      "pdf",
      "doc",
      "docx",
      "ppt",
      "pptx",
      "xls",
      "xlsx",
      "zip",
      "txt",
      "md",
      "jpg",
      "jpeg",
      "png",
    ];
    const extension = file.name.split(".").pop()?.toLowerCase();
    if (!allowedExtensions.includes(extension)) {
      throw new Error("该文件类型不在允许范围内。");
    }
    return file;
  }

  function sanitizeFileName(value) {
    return String(value || "file").replace(/[\\/:*?"<>|]/g, "_");
  }

  function downloadText(filename, content, mime = "text/plain;charset=utf-8") {
    const blob = new Blob([content], { type: mime });
    const url = URL.createObjectURL(blob);
    const link = document.createElement("a");
    link.href = url;
    link.download = sanitizeFileName(filename);
    document.body.appendChild(link);
    link.click();
    link.remove();
    window.setTimeout(() => URL.revokeObjectURL(url), 1000);
  }

  function csvCell(value) {
    return `"${String(value ?? "").replace(/"/g, '""')}"`;
  }

  function exportSubmissionsCSV(assignmentId) {
    const assignment = assignmentById(assignmentId);
    if (!assignment) return;
    const rows = [
      ["学号", "姓名", "班级", "提交时间", "状态", "分数", "评语"],
      ...state.submissions
        .filter((submission) => submission.assignmentId === assignmentId)
        .map((submission) => {
          const student = userById(submission.studentId);
          return [
            student?.id || "",
            student?.name || "",
            student?.className || "",
            formatDateTime(submission.submittedAt),
            STATUS_LABELS[submission.status] || submission.status,
            submission.score ?? "",
            submission.feedback || "",
          ];
        }),
    ];
    const csv = "\uFEFF" + rows.map((row) => row.map(csvCell).join(",")).join("\r\n");
    downloadText(`${assignment.title}-提交成绩.csv`, csv, "text/csv;charset=utf-8");
    showToast("成绩表已导出为 CSV 文件。");
  }

  function applyUserTableFilters() {
    const query = document.getElementById("user-search")?.value.trim().toLowerCase() || "";
    const role = document.getElementById("user-role-filter")?.value || "all";
    document.querySelectorAll("[data-user-row]").forEach((row) => {
      const matchQuery = !query || row.dataset.search.includes(query);
      const matchRole = role === "all" || row.dataset.role === role;
      row.hidden = !(matchQuery && matchRole);
    });
  }

  function openNotification(notificationId) {
    const item = state.notifications.find((notification) => notification.id === notificationId);
    if (!item) return;
    item.read = true;
    saveState();
    if (item.link) {
      if (location.hash === item.link) render();
      else navigate(item.link);
    } else {
      render();
    }
  }

  document.addEventListener("click", (event) => {
    const target = event.target;
    const routeElement = target.closest("[data-route]");
    if (routeElement) {
      event.preventDefault();
      uiState.modal = null;
      navigate(routeElement.dataset.route);
      return;
    }

    const actionElement = target.closest("[data-action]");
    if (!actionElement) return;
    const action = actionElement.dataset.action;
    const id = actionElement.dataset.id || "";

    if (action === "modal-backdrop") {
      if (!target.closest(".modal")) closeModal();
      return;
    }

    switch (action) {
      case "close-modal":
        closeModal();
        break;
      case "login-role":
        uiState.loginRole = actionElement.dataset.role;
        uiState.loginError = "";
        render();
        break;
      case "toggle-password": {
        const input = document.getElementById("login-password");
        if (input) input.type = input.type === "password" ? "text" : "password";
        break;
      }
      case "logout":
        state.sessionUserId = null;
        saveState();
        uiState.modal = null;
        {
          const url = new URL(location.href);
          url.searchParams.delete("demo");
          history.replaceState(null, "", `${url.pathname}${url.search}`);
        }
        render();
        showToast("已安全退出登录。");
        break;
      case "reset-demo":
        if (!confirm("确定重置全部演示数据吗？当前新增、提交和批阅记录将恢复为初始状态。")) break;
        localStorage.removeItem(STORAGE_KEY);
        state = createSeedState();
        state.sessionUserId = null;
        uiState.modal = null;
        uiState.assignmentFilter = "all";
        {
          const url = new URL(location.href);
          url.searchParams.delete("demo");
          history.replaceState(null, "", `${url.pathname}${url.search}`);
        }
        render();
        showToast("演示数据已恢复为初始状态。");
        break;
      case "filter-assignments":
        uiState.assignmentFilter = actionElement.dataset.filter || "all";
        render();
        break;
      case "show-resubmit":
        uiState.resubmitAssignmentId = id;
        render();
        window.requestAnimationFrame(() =>
          document.getElementById("submission-form-section")?.scrollIntoView({ behavior: "smooth" }),
        );
        break;
      case "reader-jump":
        document.getElementById(actionElement.dataset.target)?.scrollIntoView({ behavior: "smooth" });
        break;
      case "download-resource":
        downloadResource(id);
        break;
      case "download-attachment":
        downloadAssignmentAttachment(id);
        break;
      case "download-submission":
        downloadSubmissionSummary(id);
        break;
      case "export-submissions":
        exportSubmissionsCSV(actionElement.dataset.assignment);
        break;
      case "filter-submissions":
        break;
      case "filter-resources":
        uiState.resourceCourseFilter = actionElement.dataset.filter || "all";
        render();
        break;
      case "open-user-modal":
        setModal({ type: "user-form", id });
        break;
      case "import-users":
        setModal({ type: "user-import" });
        break;
      case "open-class-modal":
        setModal({ type: "class-form", id });
        break;
      case "open-announcement-modal":
        setModal({ type: "announcement-form", id });
        break;
      case "ask-question":
        setModal({
          type: "ask-question",
          courseId: actionElement.dataset.course || "",
          assignmentId: actionElement.dataset.assignment || "",
        });
        break;
      case "reply-question":
        setModal({ type: "reply-question", id });
        break;
      case "pin-question": {
        const question = state.questions.find((item) => item.id === id);
        if (question) {
          question.pinned = !question.pinned;
          saveState();
          showToast(question.pinned ? "问题已置顶。" : "已取消置顶。");
          render();
        }
        break;
      }
      case "like-question": {
        const user = currentUser();
        const question = state.questions.find((item) => item.id === id);
        if (question && user.role === "student") {
          question.likes = question.likes || [];
          question.likes = question.likes.includes(user.id)
            ? question.likes.filter((userId) => userId !== user.id)
            : [...question.likes, user.id];
          saveState();
          render();
        }
        break;
      }
      case "scroll-to-question":
        document.getElementById(`question-${id}`)?.scrollIntoView({ behavior: "smooth" });
        break;
      case "new-resource-version":
        setModal({ type: "resource-version", id });
        break;
      case "toggle-resource": {
        const resource = resourceById(id);
        if (resource) {
          resource.status = resource.status === "published" ? "offline" : "published";
          resource.uploadedAt = toLocalISO(new Date());
          saveState();
          addAudit(
            resource.status === "published" ? "上架资料" : "下架资料",
            `${currentUser().name}${resource.status === "published" ? "上架" : "下架"}了《${resource.title}》`,
          );
          saveState();
          showToast(resource.status === "published" ? "资料已重新上架。" : "资料已下架。");
          render();
        }
        break;
      }
      case "edit-course":
        setModal({ type: "edit-course", id });
        break;
      case "open-course-modal":
        setModal({ type: "edit-course", id: "" });
        break;
      case "reset-user-password":
        if (confirm("确定将该用户的密码重置为 123456 吗？")) {
          const user = userById(id);
          if (user) {
            user.password = "123456";
            saveState();
            addAudit("重置密码", `${currentUser().name}重置了${user.name}的登录密码`);
            saveState();
            showToast("密码已重置为 123456。");
            render();
          }
        }
        break;
      case "toggle-user-status": {
        const user = userById(id);
        if (!user) break;
        if (user.id === currentUser().id) {
          showToast("不能停用当前登录账号。", "error");
          break;
        }
        if (confirm(`确定${user.status === "active" ? "停用" : "启用"}账号“${user.name}”吗？`)) {
          user.status = user.status === "active" ? "disabled" : "active";
          saveState();
          addAudit(
            user.status === "active" ? "启用账号" : "停用账号",
            `${currentUser().name}${user.status === "active" ? "启用" : "停用"}了${user.name}的账号`,
          );
          saveState();
          showToast(`账号已${user.status === "active" ? "启用" : "停用"}。`);
          render();
        }
        break;
      }
      case "delete-user": {
        const user = userById(id);
        if (!user) break;
        if (user.id === currentUser().id) {
          showToast("不能删除当前登录账号。", "error");
          break;
        }
        const hasBusinessData =
          state.submissions.some((submission) => submission.studentId === user.id) ||
          state.courses.some((course) => course.teacherId === user.id) ||
          state.classes.some((item) => item.teacherId === user.id);
        if (hasBusinessData) {
          showToast("该账号存在课程或提交记录，为保证数据完整性不能删除，可改为停用。", "error");
          break;
        }
        if (confirm(`确定删除账号“${user.name}”吗？此操作不可撤销。`)) {
          state.users = state.users.filter((item) => item.id !== user.id);
          state.notifications = state.notifications.filter((item) => item.userId !== user.id);
          saveState();
          addAudit("删除账号", `${currentUser().name}删除了${user.name}的账号`);
          saveState();
          showToast("账号已删除。");
          render();
        }
        break;
      }
      case "delete-class": {
        const classItem = classById(id);
        if (!classItem) break;
        const referenced =
          state.courses.some((course) => course.classIds.includes(id)) ||
          state.users.some((user) => user.classId === id);
        if (referenced) {
          showToast("该班级仍关联课程或学生，不能直接删除。", "error");
          break;
        }
        if (confirm(`确定删除班级“${classItem.name}”吗？`)) {
          state.classes = state.classes.filter((item) => item.id !== id);
          saveState();
          addAudit("删除班级", `${currentUser().name}删除了${classItem.name}`);
          saveState();
          showToast("班级已删除。");
          render();
        }
        break;
      }
      case "toggle-announcement": {
        const item = state.announcements.find((entry) => entry.id === id);
        if (item) {
          item.status = item.status === "offline" ? "published" : "offline";
          saveState();
          addAudit(
            item.status === "offline" ? "下架公告" : "上架公告",
            `${currentUser().name}${item.status === "offline" ? "下架" : "重新上架"}了《${item.title}》`,
          );
          saveState();
          showToast(item.status === "offline" ? "公告已下架。" : "公告已重新发布。");
          render();
        }
        break;
      }
      case "open-announcement":
        setModal({ type: "announcement-view", id });
        break;
      case "open-notification":
        openNotification(id);
        break;
      case "mark-all-read": {
        const user = currentUser();
        state.notifications.forEach((item) => {
          if (item.userId === user.id) item.read = true;
        });
        saveState();
        showToast("所有消息已标记为已读。");
        render();
        break;
      }
      case "send-learning-reminder": {
        const user = currentUser();
        const courses = teacherCourses(user.id);
        const classIds = new Set(courses.flatMap((course) => course.classIds));
        const students = state.users.filter(
          (item) => item.role === "student" && classIds.has(item.classId) && item.status === "active",
        );
        students.forEach((student) => {
          notify(student.id, {
            type: "deadline",
            title: "学习进度提醒",
            message: `${user.name}老师提醒你及时检查待交作业，逾期提交将标记为迟交。`,
            link: "#/student/assignments",
          });
        });
        saveState();
        showToast(`已向 ${students.length} 名演示学生发送站内提醒。`);
        render();
        break;
      }
      default:
        break;
    }
  });

  document.addEventListener("change", (event) => {
    const target = event.target;
    if (target.matches("[data-live-filter='user-role']")) {
      applyUserTableFilters();
      return;
    }
    if (target.matches("[data-change-action='filter-submissions']")) {
      uiState.submissionAssignmentId = target.value;
      navigate(`#/teacher/submissions?assignment=${target.value}`);
      return;
    }
    if (target.matches("[data-change-action='question-course']")) {
      uiState.modal = {
        ...uiState.modal,
        courseId: target.value,
        assignmentId: "",
      };
      render();
      return;
    }
    if (target.matches(".file-drop input[type='file']")) {
      const drop = target.closest(".file-drop");
      const file = target.files?.[0];
      if (drop) {
        drop.classList.toggle("has-file", Boolean(file));
        const strong = drop.querySelector("strong");
        if (strong) strong.textContent = file ? file.name : "点击选择文件";
      }
    }
  });

  document.addEventListener("input", (event) => {
    if (event.target.matches("[data-live-filter='users']")) applyUserTableFilters();
  });

  document.addEventListener("submit", (event) => {
    const form = event.target;
    if (!(form instanceof HTMLFormElement)) return;
    const formType = form.dataset.form;
    if (!formType) return;
    event.preventDefault();
    try {
      const data = new FormData(form);
      if (formType === "login") handleLogin(data);
      if (formType === "submission") handleSubmission(form, data);
      if (formType === "assignment") handleAssignment(form, data);
      if (formType === "grade") handleGrade(data);
      if (formType === "resource") handleResource(form, data);
      if (formType === "user") handleUser(form, data);
      if (formType === "import-users") handleUserImport(data);
      if (formType === "class") handleClass(form, data);
      if (formType === "announcement") handleAnnouncement(form, data);
      if (formType === "question") handleQuestion(form, data);
      if (formType === "reply") handleReply(form, data);
      if (formType === "resource-version") handleResourceVersion(form, data);
      if (formType === "course") handleCourse(form, data);
      if (formType === "settings") handleSettings(form, data);
    } catch (error) {
      console.error(error);
      showToast(error.message || "操作失败，请检查输入。", "error");
    }
  });

  function handleLogin(data) {
    const userId = String(data.get("userId") || "").trim();
    const password = String(data.get("password") || "");
    const user = state.users.find((item) => item.id.toLowerCase() === userId.toLowerCase());
    if (!user || user.password !== password) {
      uiState.loginError = "账号或密码不正确，请检查后重试。";
      render();
      return;
    }
    if (user.status !== "active") {
      uiState.loginError = "该账号已停用，请联系系统管理员。";
      render();
      return;
    }
    state.sessionUserId = user.id;
    uiState.loginError = "";
    saveState();
    navigate(`#/${user.role}/home`);
    showToast(`欢迎回来，${user.name}。`);
  }

  function handleSubmission(form, data) {
    const user = currentUser();
    const assignment = assignmentById(form.dataset.assignmentId);
    if (!assignment) throw new Error("作业不存在。");
    if (!studentCourses(user).some((course) => course.id === assignment.courseId)) {
      throw new Error("你没有提交该作业的权限。");
    }
    const text = String(data.get("text") || "").trim();
    const fileInput = form.elements.namedItem("attachment");
    const hasFileField = Boolean(fileInput);
    const file = fileMeta(form);
    validateFile(file, assignment.submitType === "file");
    if (assignment.submitType === "text" && !text) throw new Error("请填写在线文本内容。");
    if (assignment.submitType === "both" && !text && !file) {
      throw new Error("请填写文本内容或选择附件。");
    }
    if (assignment.submitType === "file" && !file) throw new Error("请选择需要提交的附件。");
    if (!hasFileField && assignment.submitType !== "text") {
      console.warn("Unexpected submission form without file input.");
    }
    const existing = submissionFor(assignment.id, user.id);
    const late = Date.now() > new Date(assignment.deadline).getTime();
    if (existing) {
      existing.text = text;
      existing.fileName = file?.name || "";
      existing.fileSize = file?.size || "";
      existing.submittedAt = toLocalISO(new Date());
      existing.status = late ? "late" : "submitted";
      existing.score = null;
      existing.feedback = "";
      existing.gradedAt = "";
    } else {
      state.submissions.push({
        id: uid("SUB"),
        assignmentId: assignment.id,
        studentId: user.id,
        submittedAt: toLocalISO(new Date()),
        text,
        fileName: file?.name || "",
        fileSize: file?.size || "",
        status: late ? "late" : "submitted",
        score: null,
        feedback: "",
        gradedAt: "",
      });
    }
    const course = courseById(assignment.courseId);
    notify(course.teacherId, {
      type: "submit",
      title: "收到学生作业提交",
      message: `${user.name}提交了《${assignment.title}》${late ? "（迟交）" : ""}。`,
      link: `#/teacher/grade/${existing?.id || state.submissions.at(-1).id}`,
    });
    addAudit("提交作业", `${user.name}提交了《${assignment.title}》`);
    saveState();
    uiState.resubmitAssignmentId = null;
    navigate(`#/student/assignment/${assignment.id}`);
    showToast(late ? "作业已提交并记录为迟交。" : "作业提交成功。");
  }

  function handleAssignment(form, data) {
    const user = currentUser();
    const id = form.dataset.id;
    const existing = id ? assignmentById(id) : null;
    const course = courseById(String(data.get("courseId")));
    if (!course || course.teacherId !== user.id) {
      throw new Error("教师只能管理本人授课课程的作业。");
    }
    const title = String(data.get("title") || "").trim();
    const content = String(data.get("content") || "").trim();
    const deadline = String(data.get("deadline") || "");
    const maxScore = Number(data.get("maxScore") || 100);
    if (!title || !content || !deadline) throw new Error("请完整填写作业信息。");
    if (Number.isNaN(new Date(deadline).getTime())) throw new Error("截止时间格式不正确。");
    if (!Number.isFinite(maxScore) || maxScore < 1 || maxScore > 150) {
      throw new Error("作业满分应在 1-150 之间。");
    }
    const file = validateFile(fileMeta(form), false);
    if (existing) {
      if (existing.courseId !== course.id && state.submissions.some((item) => item.assignmentId === existing.id)) {
        throw new Error("已有学生提交的作业不能更换所属课程。");
      }
      Object.assign(existing, {
        courseId: course.id,
        title,
        content,
        deadline,
        submitType: String(data.get("submitType") || "both"),
        attachment: file?.name || existing.attachment || "",
        attachmentSize: file?.size || existing.attachmentSize || "",
        maxScore,
      });
    } else {
      state.assignments.push({
        id: uid("A"),
        courseId: course.id,
        title,
        content,
        deadline,
        submitType: String(data.get("submitType") || "both"),
        attachment: file?.name || "",
        attachmentSize: file?.size || "",
        maxScore,
        status: "published",
        createdAt: toLocalISO(new Date()),
      });
    }
    const students = state.users.filter(
      (item) => item.role === "student" && course.classIds.includes(item.classId) && item.status === "active",
    );
    students.forEach((student) => {
      notify(student.id, {
        type: "assignment",
        title: existing ? "作业信息已更新" : "发布新作业",
        message: `《${course.name}》课程发布了“${title}”，截止时间 ${formatDateTime(deadline)}。`,
        link: `#/student/assignment/${existing?.id || state.assignments.at(-1).id}`,
      });
    });
    addAudit(existing ? "编辑作业" : "发布作业", `${user.name}${existing ? "更新" : "发布"}了《${title}》`);
    saveState();
    navigate("#/teacher/assignments");
    showToast(existing ? "作业修改已保存。" : `作业已发布，${students.length} 名学生已收到通知。`);
  }

  function handleGrade(data) {
    const user = currentUser();
    const submissionId = document.querySelector("form[data-form='grade']")?.dataset.id;
    const submission = submissionById(submissionId);
    if (!submission) throw new Error("提交记录不存在。");
    const assignment = assignmentById(submission.assignmentId);
    const course = courseById(assignment?.courseId);
    if (!assignment || course.teacherId !== user.id) throw new Error("无权批阅该提交。");
    const score = Number(data.get("score"));
    const status = String(data.get("status"));
    const feedback = String(data.get("feedback") || "").trim();
    if (!Number.isFinite(score) || score < 0 || score > assignment.maxScore) {
      throw new Error(`分数应在 0-${assignment.maxScore} 之间。`);
    }
    if (!feedback) throw new Error("请填写教师评语。");
    Object.assign(submission, {
      score,
      status,
      feedback,
      gradedAt: toLocalISO(new Date()),
    });
    notify(submission.studentId, {
      type: status === "returned" ? "return" : "grade",
      title: status === "returned" ? "作业被退回" : "作业已批阅",
      message:
        status === "returned"
          ? `《${assignment.title}》需要根据教师反馈修改后重新提交。`
          : `《${assignment.title}》已完成批阅，得分 ${score} 分。`,
      link: `#/student/assignment/${assignment.id}`,
    });
    addAudit(
      status === "returned" ? "退回作业" : "批阅作业",
      `${user.name}${status === "returned" ? "退回了" : "批阅了"}${userById(submission.studentId)?.name || "学生"}的《${assignment.title}》`,
    );
    saveState();
    navigate(`#/teacher/submissions?assignment=${assignment.id}`);
    showToast(status === "returned" ? "作业已退回并通知学生。" : "批阅结果已保存并通知学生。");
  }

  function handleResource(form, data) {
    const user = currentUser();
    const course = courseById(String(data.get("courseId")));
    if (!course || course.teacherId !== user.id) throw new Error("无权在该课程发布资料。");
    const file = fileMeta(form);
    validateFile(file, true);
    const title = String(data.get("title") || "").trim();
    const summary = String(data.get("summary") || "").trim();
    const version = String(data.get("version") || "v1.0").trim();
    const visibility = String(data.get("visibility") || "course");
    if (!title || !summary) throw new Error("请完整填写资料信息。");
    const visibleClassIds =
      visibility === "course"
        ? course.classIds
        : course.classIds.includes(visibility)
          ? [visibility]
          : course.classIds;
    const resource = {
      id: uid("R"),
      courseId: course.id,
      title,
      category: String(data.get("category") || "参考资料"),
      fileName: file.name,
      fileSize: file.size,
      version,
      visibleClassIds,
      status: "published",
      uploadedAt: toLocalISO(new Date()),
      summary,
      chapters: [
        {
          title: "资料说明",
          paragraphs: [summary],
          bullets: ["资料已按所选班级范围发布。", `文件大小 ${file.size}，版本 ${version}。`],
        },
      ],
    };
    state.resources.unshift(resource);
    state.users
      .filter(
        (student) =>
          student.role === "student" &&
          student.status === "active" &&
          visibleClassIds.includes(student.classId),
      )
      .forEach((student) => {
        notify(student.id, {
          type: "resource",
          title: "新教学资料",
          message: `《${course.name}》课程新增资料“${title}”。`,
          link: `#/student/resource/${resource.id}`,
        });
      });
    addAudit("发布资料", `${user.name}在《${course.name}》发布了${title}`);
    saveState();
    navigate("#/teacher/resources");
    showToast("教学资料已发布。");
  }

  function handleUser(form, data) {
    const editingId = form.dataset.id;
    const existing = editingId ? userById(editingId) : null;
    const id = String(data.get("id") || "").trim().toUpperCase();
    const name = String(data.get("name") || "").trim();
    const role = String(data.get("role") || "student");
    const department = String(data.get("department") || "").trim();
    const secondary = String(data.get("secondary") || "").trim();
    const password = String(data.get("password") || "").trim();
    const phone = String(data.get("phone") || "").trim();
    const status = String(data.get("status") || "active");
    if (!id || !name || !department) throw new Error("账号、姓名和所属单位不能为空。");
    if (!ROLE_LABELS[role]) throw new Error("角色不合法。");
    if (!existing && state.users.some((user) => user.id.toLowerCase() === id.toLowerCase())) {
      throw new Error("该账号已存在。");
    }
    if (!existing && !password) throw new Error("新增用户需要设置初始密码。");
    const targetClass = state.classes.find(
      (item) => item.id === secondary.toUpperCase() || item.name === secondary,
    );
    const payload = {
      id: existing?.id || id,
      name,
      role,
      department,
      phone,
      status,
      password: password || existing?.password || "123456",
      ...(role === "student"
        ? {
            className: targetClass?.name || secondary || existing?.className || "未分班",
            classId: targetClass?.id || existing?.classId || state.classes[0]?.id,
            major: targetClass?.major || existing?.major || "",
            grade: targetClass?.grade || existing?.grade || "",
            courseIds: existing?.courseIds || state.courses.filter((course) => course.classIds.includes(targetClass?.id)).map((course) => course.id),
          }
        : {
            title: secondary || existing?.title || ROLE_LABELS[role],
            className: "",
            classId: "",
          }),
    };
    if (existing) Object.assign(existing, payload);
    else state.users.push(payload);
    saveState();
    addAudit(existing ? "编辑用户" : "新增用户", `${currentUser().name}${existing ? "编辑" : "新增"}了${name}的账号`);
    saveState();
    uiState.modal = null;
    render();
    showToast(existing ? "用户信息已更新。" : "用户已新增。");
  }

  function handleUserImport(data) {
    const lines = String(data.get("rows") || "")
      .split(/\r?\n/)
      .map((line) => line.trim())
      .filter(Boolean);
    if (!lines.length) throw new Error("请至少输入一条用户数据。");
    let imported = 0;
    const errors = [];
    lines.forEach((line, index) => {
      const cells = line.split(/[,，]/).map((cell) => cell.trim());
      const [id, name, role, secondary, department] = cells;
      if (!id || !name || !ROLE_LABELS[role]) {
        errors.push(`第 ${index + 1} 行格式不正确`);
        return;
      }
      if (state.users.some((user) => user.id.toLowerCase() === id.toLowerCase())) {
        errors.push(`第 ${index + 1} 行账号已存在`);
        return;
      }
      const targetClass = state.classes.find(
        (item) => item.id === String(secondary || "").toUpperCase() || item.name === secondary,
      );
      state.users.push({
        id: id.toUpperCase(),
        name,
        role,
        password: "123456",
        status: "active",
        department: department || (role === "student" ? targetClass?.major || "计算机科学与工程学院" : "教务处"),
        phone: "",
        ...(role === "student"
          ? {
              className: targetClass?.name || "未分班",
              classId: targetClass?.id || state.classes[0]?.id,
              major: targetClass?.major || "",
              grade: targetClass?.grade || "",
              courseIds: targetClass
                ? state.courses.filter((course) => course.classIds.includes(targetClass.id)).map((course) => course.id)
                : [],
            }
          : { title: secondary || ROLE_LABELS[role] }),
      });
      imported += 1;
    });
    if (!imported) throw new Error(errors[0] || "没有可导入的用户。");
    addAudit("批量导入用户", `${currentUser().name}批量导入了 ${imported} 个账号`);
    saveState();
    uiState.modal = null;
    render();
    showToast(
      errors.length
        ? `成功导入 ${imported} 个账号，${errors.length} 行被跳过。`
        : `成功导入 ${imported} 个账号，初始密码均为 123456。`,
    );
  }

  function handleClass(form, data) {
    const id = form.dataset.id;
    const existing = id ? classById(id) : null;
    const name = String(data.get("name") || "").trim();
    if (!name) throw new Error("班级名称不能为空。");
    const payload = {
      id: existing?.id || uid("C"),
      name,
      major: String(data.get("major") || "").trim(),
      grade: String(data.get("grade") || "").trim(),
      teacherId: String(data.get("teacherId") || ""),
      studentCount: Number(data.get("studentCount") || 0),
      room: String(data.get("room") || "").trim(),
    };
    if (existing) Object.assign(existing, payload);
    else state.classes.push(payload);
    saveState();
    addAudit(existing ? "编辑班级" : "新增班级", `${currentUser().name}${existing ? "编辑" : "新增"}了${name}`);
    saveState();
    uiState.modal = null;
    render();
    showToast(existing ? "班级信息已更新。" : "班级已新增。");
  }

  function handleAnnouncement(form, data) {
    const id = form.dataset.id;
    const existing = id ? state.announcements.find((item) => item.id === id) : null;
    const title = String(data.get("title") || "").trim();
    const content = String(data.get("content") || "").trim();
    const startAt = String(data.get("startAt") || "");
    if (!title || !content || !startAt) throw new Error("请完整填写公告信息。");
    const payload = {
      title,
      content,
      audience: String(data.get("audience") || "all"),
      status: String(data.get("status") || "published"),
      startAt,
      endAt: String(data.get("endAt") || ""),
      createdAt: existing?.createdAt || toLocalISO(new Date()),
    };
    if (existing) Object.assign(existing, payload);
    else state.announcements.unshift({ id: uid("N"), ...payload });
    saveState();
    addAudit(existing ? "编辑公告" : "发布公告", `${currentUser().name}${existing ? "编辑" : "发布"}了《${title}》`);
    saveState();
    uiState.modal = null;
    render();
    showToast(existing ? "公告已更新。" : "公告已发布。");
  }

  function handleQuestion(form, data) {
    const user = currentUser();
    const course = courseById(String(data.get("courseId")));
    if (!course || !studentCourses(user).some((item) => item.id === course.id)) {
      throw new Error("请选择本人可访问的课程。");
    }
    const content = String(data.get("content") || "").trim();
    if (content.length < 5) throw new Error("问题内容至少需要 5 个字。");
    const assignmentId = String(data.get("assignmentId") || "");
    const assignment = assignmentId ? assignmentById(assignmentId) : null;
    if (assignment && assignment.courseId !== course.id) {
      throw new Error("关联作业与所选课程不一致。");
    }
    const question = {
      id: uid("Q"),
      courseId: course.id,
      assignmentId: assignment?.id || "",
      studentId: user.id,
      content,
      createdAt: toLocalISO(new Date()),
      pinned: false,
      likes: [],
      replies: [],
    };
    state.questions.unshift(question);
    notify(course.teacherId, {
      type: "question",
      title: "收到新的课程提问",
      message: `${user.name}在《${course.name}》课程中提出了新的问题。`,
      link: "#/teacher/questions",
    });
    addAudit("发起提问", `${user.name}在《${course.name}》发起课程提问`);
    saveState();
    uiState.modal = null;
    navigate("#/student/questions");
    showToast("问题已提交，教师回复后会通知你。");
  }

  function handleReply(form, data) {
    const user = currentUser();
    const question = state.questions.find((item) => item.id === form.dataset.id);
    if (!question) throw new Error("问题不存在。");
    const course = courseById(question.courseId);
    if (user.role !== "teacher" || course?.teacherId !== user.id) {
      throw new Error("只能回复本人授课课程的问题。");
    }
    const content = String(data.get("content") || "").trim();
    if (!content) throw new Error("请填写回复内容。");
    question.replies = question.replies || [];
    const existing = question.replies[0];
    if (existing) {
      existing.content = content;
      existing.createdAt = toLocalISO(new Date());
    } else {
      question.replies.push({
        id: uid("REP"),
        teacherId: user.id,
        content,
        createdAt: toLocalISO(new Date()),
      });
    }
    notify(question.studentId, {
      type: "question",
      title: existing ? "教师补充了问题回复" : "教师回复了你的问题",
      message: `${course.name}课程的教师已回复你的提问。`,
      link: "#/student/questions",
    });
    addAudit("回复问题", `${user.name}回复了${userById(question.studentId)?.name || "学生"}的课程提问`);
    saveState();
    uiState.modal = null;
    render();
    showToast("回复已发送。");
  }

  function handleResourceVersion(form, data) {
    const user = currentUser();
    const resource = resourceById(form.dataset.id);
    if (!resource) throw new Error("资料不存在。");
    const course = courseById(resource.courseId);
    if (course?.teacherId !== user.id) throw new Error("无权更新该资料。");
    const version = String(data.get("version") || "").trim();
    if (!/^v\d+\.\d+$/.test(version)) throw new Error("版本号格式应为 v1.0、v1.1 等。");
    const file = fileMeta(form);
    validateFile(file, false);
    const oldVersion = {
      version: resource.version,
      fileName: resource.fileName,
      fileSize: resource.fileSize,
      summary: resource.summary,
      uploadedAt: resource.uploadedAt,
    };
    resource.versionHistory = [...(resource.versionHistory || []), oldVersion];
    resource.version = version;
    resource.summary = String(data.get("summary") || "").trim();
    resource.uploadedAt = toLocalISO(new Date());
    if (file) {
      resource.fileName = file.name;
      resource.fileSize = file.size;
    }
    saveState();
    addAudit("更新资料版本", `${user.name}将《${resource.title}》更新至 ${version}`);
    saveState();
    uiState.modal = null;
    render();
    showToast("教学资料新版本已发布。");
  }

  function handleCourse(form, data) {
    const user = currentUser();
    const existing = form.dataset.id ? courseById(form.dataset.id) : null;
    if (existing && existing.teacherId !== user.id) throw new Error("无权编辑该课程。");
    const classIds = data.getAll("classIds");
    if (!classIds.length) throw new Error("请至少选择一个对应教学班。");
    const code = String(data.get("code") || "").trim().toUpperCase();
    if (!code) throw new Error("课程代码不能为空。");
    if (state.courses.some((course) => course.code === code && course.id !== existing?.id)) {
      throw new Error("该课程代码已存在。");
    }
    const course = existing || {
      id: uid("C"),
      code,
      shortName: String(data.get("name") || "").trim().slice(0, 2) || "课程",
      teacherId: user.id,
      classIds: [],
      term: state.settings.term,
      credit: 2,
      property: "专业必修",
      room: "",
      schedule: "",
      color: ["#0f9f89", "#3978d4", "#a06b27", "#7a63cb"][state.courses.length % 4],
      tint: ["#e8f7f3", "#edf4ff", "#fff6e8", "#f2efff"][state.courses.length % 4],
      intro: "",
      syllabus: "",
    };
    Object.assign(course, {
      code,
      name: String(data.get("name") || "").trim(),
      shortName: String(data.get("name") || "").trim().slice(0, 2) || "课程",
      property: String(data.get("property") || "专业必修"),
      credit: Number(data.get("credit") || 2),
      schedule: String(data.get("schedule") || "").trim(),
      room: String(data.get("room") || "").trim(),
      classIds,
      intro: String(data.get("intro") || "").trim(),
      syllabus: String(data.get("syllabus") || "").trim(),
    });
    if (!existing) state.courses.push(course);
    saveState();
    addAudit(existing ? "编辑课程" : "新增课程", `${user.name}${existing ? "更新" : "创建"}了《${course.name}》课程`);
    saveState();
    uiState.modal = null;
    render();
    showToast(existing ? "课程信息已保存。" : "课程已创建。");
  }

  function handleSettings(form, data) {
    const maxUploadMB = Number(data.get("maxUploadMB") || 50);
    if (!Number.isFinite(maxUploadMB) || maxUploadMB < 1 || maxUploadMB > 50) {
      throw new Error("附件上限应在 1-50MB 之间。");
    }
    state.settings = {
      ...state.settings,
      schoolName: String(data.get("schoolName") || "").trim(),
      platformName: String(data.get("platformName") || "").trim(),
      term: String(data.get("term") || "").trim(),
      maxUploadMB,
      allowedTypes: String(data.get("allowedTypes") || "").trim(),
      dataMode: String(data.get("dataMode") || "本地演示数据"),
    };
    saveState();
    addAudit("修改系统设置", `${currentUser().name}更新了平台与上传安全设置`);
    saveState();
    render();
    showToast("系统设置已保存。");
  }

  function downloadResource(resourceId) {
    const resource = resourceById(resourceId);
    if (!resource) return;
    const course = courseById(resource.courseId);
    const lines = [
      resource.title,
      `${course?.name || "课程"} · ${resource.category} · ${resource.version}`,
      "",
      resource.summary,
      "",
      ...(resource.chapters || []).flatMap((chapter) => [
        chapter.title,
        ...(chapter.paragraphs || []),
        ...(chapter.bullets || []).map((item) => `- ${item}`),
        "",
      ]),
      "说明：这是校园课业通原型的可读文本摘要，原始文件未保存在浏览器本地。",
    ];
    downloadText(`${resource.title}-${resource.version}-资料摘要.txt`, lines.join("\n"));
    showToast("资料摘要已下载。");
  }

  function downloadAssignmentAttachment(assignmentId) {
    const assignment = assignmentById(assignmentId);
    if (!assignment?.attachment) return;
    downloadText(
      `${assignment.title}-附件说明.txt`,
      `作业附件：${assignment.attachment}\n作业：${assignment.title}\n\n演示环境未保存原始二进制附件，请由授课教师提供实际文件。`,
    );
    showToast("附件说明已下载。");
  }

  function downloadSubmissionSummary(submissionId) {
    const submission = submissionById(submissionId);
    if (!submission) return;
    downloadText(
      `提交记录-${userById(submission.studentId)?.name || "学生"}.txt`,
      `学生：${userById(submission.studentId)?.name || ""}\n提交时间：${formatDateTime(submission.submittedAt)}\n提交文本：${submission.text || ""}\n附件：${submission.fileName || "无"}\n\n演示环境未保存原始文件，请从教师工作空间接入实际文件存储。`,
    );
    showToast("提交记录摘要已下载。");
  }

  window.addEventListener("hashchange", render);

  if (!state.sessionUserId) {
    render();
  }
})();

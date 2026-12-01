// faketask.cpp: the sims fake the scheduler (their own task_register(),
// every job slot runs every tick), so waking a task early changes
// nothing there.
bool task_wake(const char *) { return true; }

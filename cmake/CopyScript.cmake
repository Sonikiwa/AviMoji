file(READ "${INPUT}" CONTENT)
string(ASCII 13 CR)
string(REPLACE "${CR}" "" CONTENT "${CONTENT}")
file(WRITE "${OUTPUT}" "${CONTENT}")

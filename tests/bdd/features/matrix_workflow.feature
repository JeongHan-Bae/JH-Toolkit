Feature: A fixed-shape matrix calculates regional order values

  Scenario: Equal-length rows form a matrix
    When quantity rows 1,2;3,4 are constructed
    Then the matrix has 2 rows and 2 columns with values 1,2,3,4

  Scenario: Ragged quantity rows are rejected
    When quantity rows 1,2;3 are constructed
    Then ragged rows are rejected

  Scenario Outline: Regional quantities and product prices produce totals
    Given quantity rows <quantities> and product prices <prices>
    When regional order values are calculated
    Then matrix values <expected> have shape <rows> by <columns>

    Examples:
      | quantities  | prices | expected | rows | columns |
      | 1,2,3;4,5,6 | 7,8,9  | 50,122   | 2    | 1       |
      | 2,0,1;0,3,2 | 4,5,6  | 14,27    | 2    | 1       |
      | empty:3     | 7,8,9  | empty    | 0    | 1       |

  Scenario: Incompatible product dimensions are rejected
    When a 2 by 3 matrix is multiplied by a 2 by 1 matrix
    Then incompatible dimensions are rejected

  Scenario: A shape constructor value-initializes its elements
    When a matrix with 2 rows and 3 columns is constructed
    Then the matrix has 2 rows and 3 columns with zero values

  Scenario: A shape whose element count overflows is rejected
    When a matrix with maximum rows and 2 columns is constructed
    Then the overflowing shape is rejected

  Scenario: A coordinate inside the shape can be written and read
    When coordinate 1,2 of a 2 by 3 matrix is assigned 9
    Then the coordinate contains 9

  Scenario: A coordinate outside the declared shape is rejected
    When coordinate 2,0 of a 2 by 3 matrix is accessed
    Then the outside coordinate is rejected
